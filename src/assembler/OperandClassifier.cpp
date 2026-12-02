#include "ptasm/assembler/OperandClassifier.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/Encoder.h"
#include "ptasm/cpu/Form.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

void OperandClassifier::resolveOperands(std::vector<Section>& sections, Diagnostics& diagnostics) const {
		std::vector<Operand> noOperands;
		for (size_t blockIndex = 0; blockIndex < sections.size(); ++blockIndex) {
			for (Statement& line : sections[blockIndex].lines) {
				std::vector<Operand>* operands = operandsOf(line);
				std::vector<Operand*> all;
				for (Operand& arg : operands != nullptr ? *operands : noOperands) {
					all.push_back(&arg);
				}
				if (sequenceTarget(line) != nullptr) {
					all.push_back(sequenceTarget(line)); // resolved in place, as the operands are
				}
				for (Operand* resolving : all) {
					Operand& arg = *resolving;
					if (arg.type == ArgType::none) {
						continue;
					}
					Term const sum{.label = "", .value = symbols->evaluate(arg.terms, line.lineNumber, &line.externReferences, diagnostics)};
					classifyRelocation(sum.value, arg, line, blockIndex);
					if (arg.symbolRef) {
						arg.symbolRef->local = symbols->sectionOf(arg.symbolRef->symbol) == blockIndex;
						arg.symbolRef->global = symbols->isGlobal(arg.symbolRef->symbol);
					}
					arg.terms.clear();
					arg.terms.push_back(sum);
				}
			}
		}
	}

// Whether an operand's number is a constant ("imm"), an address in its
// own section ("local") or one elsewhere ("reloc"). Before the operands
// are resolved (while sizing), a name not yet defined is taken to be a
// label in this section; Encoder::encode catches a guess that changed the
// instruction's size.
ptasm::Word OperandClassifier::numberClass(const Operand& arg, bool resolved, size_t block) const {
        if (resolved) {
            if (!arg.symbolRef) {
                return ptasm::Word::imm;
            }
            return arg.symbolRef->local ? ptasm::Word::local : ptasm::Word::reloc;
        }
        int addresses = 0;
        ptasm::Word result = ptasm::Word::imm;
        for (const Term& term : arg.terms) {
            if (term.label.empty()) {
                continue;
            }
            if (symbols->isConstant(term.label)) {
                continue;
            }
            addresses += term.negated ? -1 : 1;
            std::optional<size_t> const labelBlock = symbols->sectionOf(term.label);
            bool const elsewhere = symbols->isExtern(term.label) || (labelBlock && *labelBlock != block);
            result = elsewhere ? ptasm::Word::reloc : ptasm::Word::local;
        }
        return addresses == 1 ? result : ptasm::Word::imm;
    }

// The operand form a line's encoding is looked up by: each operand's
// mode, in position order ("reg, [reg + imm]"). In AT&T, a bare operand
// is a memory reference ("[local]") except as a call's or jump's
// target (`call f`), as in GAS: that reading is used when the memory
// form doesn't exist and the operand feeds a call or jump field.
ptasm::Form OperandClassifier::formOf(const Statement& line, bool resolved, std::optional<size_t> block) const {
        std::vector<size_t> bare;
        size_t const section = block.value_or(layout->currentIndex());
        ptasm::Form form = modesOf(line, resolved, false, bare, section);
        const std::string& mnemonic = instructionOf(line)->mnemonic;
        if (!att || bare.empty() || encoder->hasEncoding(mnemonic, form)) {
            return form;
        }
        ptasm::Form const target = modesOf(line, resolved, true, bare, section);
        bool const allBranches = std::ranges::all_of(
            bare, [&](size_t position) { return encoder->feedsBranch(mnemonic, target, position); });
        return allBranches ? target : form;
    }

namespace {

// One operand's mode from its kind (one Operand, or an AT&T scaled index's
// two); `bareIsTarget` reads a bare operand as a value, not memory.
ptasm::Mode modeOf(ArgType type, ptasm::Word number, bool bareIsTarget) {
    using ptasm::Word;
    switch (type) {
        case ArgType::reg: return {.depth = 0, .words = {Word::reg}};
        case ArgType::registerIndirect: return {.depth = 1, .words = {Word::reg}};
        case ArgType::immediate: return {.depth = 0, .words = {number}};
        case ArgType::direct: return {.depth = bareIsTarget ? 0 : 1, .words = {number}};
        case ArgType::indexed: return {.depth = 1, .words = {Word::reg, number}};
        case ArgType::indexedIndirect: return {.depth = 2, .words = {Word::reg, number}};
        case ArgType::relative: return {.depth = 1, .words = {Word::pc, number}};
        case ArgType::relativeIndirect: return {.depth = 2, .words = {Word::pc, number}};
        default: return {};
    }
}

} // namespace

ptasm::Form OperandClassifier::modesOf(const Statement& line, bool resolved, bool bareIsTarget,
                                       std::vector<size_t>& bare, size_t block) const {
        bare.clear();
        std::vector<std::vector<const Operand*>> operands;
        for (const Operand& arg : instructionOf(line)->operands) {
            if (arg.type == ArgType::none) {
                continue;
            }
            size_t const position = arg.operand;
            operands.resize(std::max(operands.size(), position + 1));
            operands[position].push_back(&arg);
        }
        ptasm::Form form;
        for (size_t position = 0; position < operands.size(); ++position) {
            const std::vector<const Operand*>& parts = operands[position];
            if (parts.empty()) {
                continue;
            }
            ptasm::Word const number = numberClass(*parts[0], resolved, block);
            if (parts.size() == 2) { // a scaled index: base(+displacement), index+scale
                using ptasm::Word;
                if (parts[0]->type == ArgType::registerIndirect) { // no displacement: [reg + reg * imm]
                    form.push_back({.depth = 1, .words = {Word::reg, Word::reg, Word::scale}, .part = {}});
                } else {
                    form.push_back(
                        {.depth = 1, .words = {Word::reg, Word::reg, Word::scale, number}, .part = parts[0]->part});
                }
                continue;
            }
            if (parts[0]->type == ArgType::direct) {
                bare.push_back(position);
            }
            form.push_back(modeOf(parts[0]->type, number, bareIsTarget));
            form.back().part = parts[0]->part;
            if (std::string space = encoder->registerSpace(*parts[0]); !space.empty()) {
                form.back().spaces = {std::move(space)};
            }
        }
        if (encoder->usesWidths()) {
            addWidths(line, form);
        }
        return form;
    }

// A register's width from its list entry (else the general registers');
// a memory operand's from `dword ptr`, an alias, the AT&T suffix, or the
// line's register operands when they agree.
namespace {

// The next register word of `mode` without a width gets `bits`.
void widenNextRegister(ptasm::Mode& mode, int bits) {
        for (size_t word = 0; word < mode.words.size(); ++word) {
            if (mode.words[word] != ptasm::Word::reg) {
                continue;
            }
            mode.bits.resize(mode.words.size(), 0);
            if (mode.bits[word] == 0) {
                mode.bits[word] = bits;
                return;
            }
        }
    }

} // namespace

void OperandClassifier::addWidths(const Statement& line, ptasm::Form& form) const {
        const Instruction& instruction = *instructionOf(line);
        std::vector<int> registerWidths(form.size(), 0);
        std::vector<int> memoryWidths(form.size(), 0);
        for (const Operand& arg : instruction.operands) {
            if (arg.type == ArgType::none || arg.operand >= form.size()) {
                continue;
            }
            if (classifyArgType(arg.type).hasReg) {
                int const bits = encoder->registerBits(arg);
                widenNextRegister(form[arg.operand], bits);
                if (form[arg.operand].depth == 0) {
                    registerWidths[arg.operand] = bits;
                }
            }
            memoryWidths[arg.operand] = std::max(memoryWidths[arg.operand], arg.bits);
        }
        int common = 0;
        for (int const bits : registerWidths) {
            if (bits != 0) {
                common = common == 0 || common == bits ? bits : -1;
            }
        }
        for (size_t position = 0; position < form.size(); ++position) {
            if (form[position].depth == 0) {
                continue;
            }
            int width = memoryWidths[position];
            for (int const fallback : {instruction.memoryWidth, instruction.width, std::max(common, 0)}) {
                width = width != 0 ? width : fallback;
            }
            form[position].width = width;
        }
    }

std::vector<std::optional<int64_t>> OperandClassifier::localTargets(const Statement& line, size_t block) const {
        std::vector<std::optional<int64_t>> targets;
        for (const Operand& arg : instructionOf(line)->operands) {
            if (arg.type == ArgType::none) {
                continue;
            }
            targets.resize(std::max(targets.size(), arg.operand + 1));
            if (!targets[arg.operand]) {
                targets[arg.operand] = localTarget(arg, block);
            }
        }
        return targets;
    }

// One operand's local target: a label of `block`, plus constants.
std::optional<int64_t> OperandClassifier::localTarget(const Operand& arg, size_t block) const {
        if (!arg.part.empty()) {
            return std::nullopt;
        }
        if (arg.symbolRef) { // resolved: the terms are one value
            return arg.symbolRef->local && !arg.terms.empty() ? std::optional<int64_t>(arg.terms.front().value)
                                                              : std::nullopt;
        }
        int labels = 0;
        int64_t sum = 0;
        for (const Term& term : arg.terms) {
            std::optional<int64_t> const value =
                term.label.empty() ? std::optional<int64_t>(term.value) : symbols->value(term.label);
            if (!value) {
                return std::nullopt;
            }
            if (!term.label.empty() && !symbols->isConstant(term.label)) {
                labels += term.negated || symbols->sectionOf(term.label) != block ? 2 : 1;
            }
            sum += term.negated ? -*value : *value;
        }
        return labels == 1 ? std::optional<int64_t>(sum) : std::nullopt;
    }

// As constantsOf, but with the values the layout gives now: deferred
// .EQUs resolved, and label differences that cancel (end - start).
std::vector<std::optional<int64_t>> OperandClassifier::constantsNow(const Statement& line) const {
        std::vector<std::optional<int64_t>> constants = constantsOf(line);
        for (const Operand& arg : instructionOf(line)->operands) {
            if (arg.type == ArgType::none || arg.operand >= constants.size() || constants[arg.operand] ||
                arg.terms.empty() || !arg.part.empty()) {
                continue;
            }
            Term const* added = nullptr;
            if (uncancelledAddresses(arg, added) != 0) {
                continue;
            }
            int64_t sum = 0;
            bool known = true;
            for (const Term& term : arg.terms) {
                std::optional<int64_t> const value =
                    term.label.empty() ? std::optional<int64_t>(term.value) : symbols->value(term.label);
                if (!value) {
                    known = false;
                    break;
                }
                sum += term.negated ? -*value : *value;
            }
            if (known) {
                constants[arg.operand] = sum;
            }
        }
        return constants;
    }

std::vector<std::optional<int64_t>> OperandClassifier::constantsOf(const Statement& line) const {
        std::vector<std::optional<int64_t>> constants;
        for (const Operand& arg : instructionOf(line)->operands) {
            if (arg.type == ArgType::none) {
                continue;
            }
            constants.resize(std::max(constants.size(), arg.operand + 1));
            if (constants[arg.operand] || arg.terms.empty() || !arg.part.empty()) {
                continue;
            }
            constants[arg.operand] = constantSum(arg.terms);
        }
        return constants;
    }

// The terms' sum when each is a number or an .EQU constant defined so far.
std::optional<int64_t> OperandClassifier::constantSum(const std::vector<Term>& terms) const {
        int64_t sum = 0;
        for (const Term& term : terms) {
            int64_t value = term.value;
            if (!term.label.empty()) {
                std::optional<int64_t> const constant = symbols->isConstant(term.label) && !symbols->isDeferred(term.label)
                                                            ? symbols->value(term.label)
                                                            : std::nullopt;
                if (!constant) {
                    return std::nullopt;
                }
                value = *constant;
            }
            sum += term.negated ? -value : value;
        }
        return sum;
    }

// "A - B" in a data item, B one label of the item's own section and A one
// elsewhere: PC-relative against A, as GAS and llvm-mc write a jump
// table (plan 0.2:E2.T1). False, changing nothing, for any other shape.
bool OperandClassifier::fromHere(int64_t value, Operand& arg, size_t block) const {
        Term const* added = nullptr;
        Term const* subtracted = nullptr;
        for (Term const& term : arg.terms) {
            if (term.label.empty() || !symbols->isAddress(term.label)) {
                continue;
            }
            Term const*& slot = term.negated ? subtracted : added;
            if (slot != nullptr) {
                return false;
            }
            slot = &term;
        }
        if (added == nullptr || subtracted == nullptr || symbols->sectionOf(subtracted->label) != block ||
            symbols->sectionOf(added->label) == block) {
            return false;
        }
        arg.symbolRef = SymbolRef{.symbol = symbols->displayName(added->label),
                                  .addend = value - symbols->value(added->label).value_or(0),
                                  .fromHere = true};
        return true;
    }

// "A - B" in a data item, A and B in different sections or undefined, for
// a machine file that writes it as two relocations, "add" against A and
// "sub" against B, as GNU as and llvm-mc write RISC-V's (plan 0.2:E3.A12).
// False, changing nothing, for any other shape or machine file.
bool OperandClassifier::pairedDifference(int64_t value, Operand& arg, int slotBytes) const {
        if (!encoder->pairsDifferences(slotBytes * kBitsPerByte)) {
            return false;
        }
        Term const* added = nullptr;
        Term const* subtracted = nullptr;
        for (Term const& term : arg.terms) {
            if (term.label.empty() || !symbols->isAddress(term.label)) {
                continue;
            }
            Term const*& slot = term.negated ? subtracted : added;
            if (slot != nullptr) {
                return false;
            }
            slot = &term;
        }
        if (added == nullptr || subtracted == nullptr) {
            return false;
        }
        arg.symbolRef = SymbolRef{.symbol = symbols->displayName(added->label),
                                  .addend = value - symbols->value(added->label).value_or(0) +
                                            symbols->value(subtracted->label).value_or(0),
                                  .subtracted = symbols->displayName(subtracted->label)};
        return true;
    }

// Labels of one section cancel in pairs (end - start is a constant).
// Returns how many sections are left with a nonzero count; `added` is
// the label to relocate against when exactly one is left, added once.
int OperandClassifier::uncancelledAddresses(const Operand& arg, Term const*& added) const {
        std::map<std::string, int> netBySection;
        std::map<std::string, Term const*> addedBySection;
        for (Term const& term : arg.terms) {
            if (term.label.empty() || !symbols->isAddress(term.label)) {
                continue;
            }
            std::optional<size_t> const block = symbols->sectionOf(term.label);
            std::string const section = block ? std::to_string(*block) : "extern " + symbols->key(term.label);
            netBySection[section] += term.negated ? -1 : 1;
            if (!term.negated) {
                addedBySection[section] = &term;
            }
        }
        int remaining = 0;
        added = nullptr;
        for (const auto& [section, net] : netBySection) {
            if (net != 0) {
                ++remaining;
                added = net == 1 ? addedBySection[section] : nullptr;
            }
        }
        return remaining;
    }

void OperandClassifier::classifyRelocation(int64_t value, Operand& arg, Statement& line, size_t block) const {
        Term const* symbolTerm = nullptr;
        int const remaining = uncancelledAddresses(arg, symbolTerm);
        if (remaining == 0) {
            return;
        }
        if (remaining == 2 && dataOf(line) != nullptr &&
            (pairedDifference(value, arg, dataOf(line)->slotBytes) || fromHere(value, arg, block))) {
            return;
        }
        if (remaining > 1 || symbolTerm == nullptr) {
            std::string expression;
            for (Term const& term : arg.terms) {
                if (!expression.empty() || term.negated) {
                    expression += term.negated ? " - " : " + ";
                }
                expression += term.label.empty() ? std::to_string(term.value) : term.label;
            }
            line.unrelocatableExpressions.push_back(expression);
            return;
        }
        // The as-defined spelling for a local symbol, so ElfWriter's
        // .strtab entry matches whatever case the reference used; an
        // external symbol keeps its as-written spelling.
        arg.symbolRef = SymbolRef{.symbol = symbols->displayName(symbolTerm->label),
                                  .addend = value - symbols->value(symbolTerm->label).value_or(0)};
    }
