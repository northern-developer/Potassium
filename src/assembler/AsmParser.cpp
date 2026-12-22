#include "ptasm/assembler/AsmParser.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/SourceStatement.h"
#include "ptasm/cpu/Machine.h"
#include <algorithm>
#include <any>
#include <antlr4-runtime.h>
#include <cctype>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "generated/ptasmParser.h"

namespace {

// The source line of the statement that `ctx` is a part of.
size_t statementLine(const antlr4::ParserRuleContext* ctx) {
    return dynamic_cast<const antlr4::ParserRuleContext&>(*ctx->parent).getStart()->getLine();
}

} // namespace

std::string AsmParser::toUpper(std::string text)
	{
    std::ranges::transform(text, text.begin(), [](unsigned char chr) { return std::toupper(chr); });
    return text;
	}

std::any AsmParser::visitIntelProg(ptasmParser::IntelProgContext* ctx)  {
    att = false;
    visitChildren(ctx);
    return nullptr;
}

std::any AsmParser::visitIntelLine(ptasmParser::IntelLineContext* ctx)  {
return visitChildren(ctx);
}

std::any AsmParser::visitAttProg(ptasmParser::AttProgContext* ctx)  {
    att = true;
    visitChildren(ctx);
    return nullptr;
}

std::any AsmParser::visitAttLine(ptasmParser::AttLineContext* ctx)  {
return visitChildren(ctx);
}

std::any AsmParser::visitInstruction(ptasmParser::InstructionContext* ctx)  {
    std::string label;
    if (ctx->label() != nullptr) {
        label = std::any_cast<std::string>(visit(ctx->label()));// visitLabel(ctx->label()));
    }
    std::string mnemonic = "NONE";
    if (ctx->mnemonic() != nullptr) {
        mnemonic = std::any_cast<std::string>(visit(ctx->mnemonic()));
    }
    int const address = 0;
    size_t const instructionSize = 0; // filled by later based on opcode
    std::vector<std::uint8_t> const data;
    std::vector<Operand> args;

    // Up to maxOperands comma-separated operands (the active machine file's
    // maxOperands). The grammar places no upper bound, so this is where
    // the ceiling is enforced: a count over maxOperands is an explicit error,
    // not a silent truncation, checked before any operand is read.
    auto const& parsedArgs = ctx->operandList()->operand();
    if (std::cmp_greater(parsedArgs.size(), maxOperands)) {
        diagnostics->error(ctx->getStart()->getLine(),
                                       "'" + mnemonic + "' has " + std::to_string(parsedArgs.size()) +
                                           " operands; this CPU allows at most " + std::to_string(maxOperands) +
                                           " (maxOperands)");
    }
    for (size_t i = 0; i < parsedArgs.size() && std::cmp_less(i, maxOperands); ++i) {
        if (parsedArgs.at(i) == nullptr) {
            continue;
        }
        std::any const visited = visit(parsedArgs.at(i));
        // A scaled index is two entries ([base + index * scale]); any other operand one.
        std::vector<Operand> entries = visited.type() == typeid(std::vector<Operand>)
                                           ? std::any_cast<std::vector<Operand>>(visited)
                                           : std::vector<Operand>{std::any_cast<Operand>(visited)};
        for (Operand& arg : entries) {
            arg.operand = i;
            args.push_back(std::move(arg));
        }
    }

    Statement const line{.kind = Instruction{.mnemonic = mnemonic, .operands = args},
                       .address = address,
                       .size = instructionSize,
                       .bytes = data,
                       .lineNumber = statementLine(ctx)};
    if (verbose) {
        statements.emplace_back(directive::Trace{.text = "#" + ctx->parent->getText()});
    }
    statements.emplace_back(line);
    return "MARK";
}

// A name a directive or label declares: a register's name can't be one
// (E1.T1 decision 2).
std::string AsmParser::declaredName(ptasmParser::NameContext* ctx, const char* what) {
    std::string name = ctx->getText();
    if (registerNamed(name)) {
        diagnostics->error(ctx->getStart()->getLine(), "'" + name + "' is a register; it can't be " + what);
    }
    return name;
}

// A value's terms: a register isn't a value (E1.T1 decision 9). Each is
// reported, and dropped, so it isn't then reported as an undefined name.
void AsmParser::rejectRegisters(std::vector<Term>& terms, size_t line) {
    std::erase_if(terms, [&](const Term& term) {
        if (!registerNamed(term.label)) {
            return false;
        }
        diagnostics->error(line, "'" + term.label + "' is a register; it can't be a value");
        return true;
    });
}

std::vector<Term> AsmParser::valueTerms(ptasmParser::ExpressionContext* ctx) {
    std::vector<Term> terms = std::any_cast<Operand>(visit(ctx)).terms;
    rejectRegisters(terms, ctx->getStart()->getLine());
    return terms;
}

void AsmParser::handleOrg(ptasmParser::DirectiveContext* ctx) {
    statements.emplace_back(directive::Org{.line = ctx->getStart()->getLine(),
                                           .terms = valueTerms(ctx->expression())});
}

std::vector<SourceStatement> AsmParser::takeStatements() {
    std::map<std::string, int> definitions;
    for (size_t const index : gasEqus) {
        ++definitions[std::get<directive::Equ>(statements.at(index)).name];
    }
    for (size_t const index : gasEqus) {
        auto& equ = std::get<directive::Equ>(statements.at(index));
        if (definitions[equ.name] > 1) {
            statements.at(index) = directive::Set{.line = equ.line, .name = equ.name, .terms = std::move(equ.terms)};
        }
    }
    gasEqus.clear();
    return std::move(statements);
}

void AsmParser::handleEqu(ptasmParser::DirectiveContext* ctx) {
    directive::Equ equ{.line = ctx->getStart()->getLine()};
    if (ctx->name() != nullptr) {
        equ.name = declaredName(ctx->name(), "a constant");
    }
    if (ctx->expression() != nullptr) {
        equ.terms = valueTerms(ctx->expression());
    }
    if (!equ.name.empty() && isHereAlias(equ.terms)) {
        statements.emplace_back(directive::Label{.line = equ.line, .name = equ.name});
        return;
    }
    // GAS's comma form, `.equ name, value`, starts with the directive.
    if (ctx->getStart()->getType() == ptasmParser::EQU && !equ.name.empty()) {
        gasEqus.push_back(statements.size());
    }
    statements.emplace_back(std::move(equ));
}

void AsmParser::handleSet(ptasmParser::DirectiveContext* ctx) {
    size_t const line = ctx->getStart()->getLine();
    std::string name = declaredName(ctx->name(), "a constant");
    std::vector<Term> terms = valueTerms(ctx->expression());
    if (isHereAlias(terms)) {
        statements.emplace_back(directive::Label{.line = line, .name = std::move(name)});
        return;
    }
    statements.emplace_back(directive::Set{.line = line, .name = std::move(name), .terms = std::move(terms)});
}

// `. + 0`: GCC's anchors, .set .LANCHOR0, . + 0, which GNU as makes a
// label there, used before it (plan 0.2:E2.T2).
bool AsmParser::isHereAlias(const std::vector<Term>& terms) {
    if (terms.empty() || terms.front().negated || !terms.front().label.starts_with(".Lhere@")) {
        return false;
    }
    int64_t offset = 0;
    for (size_t index = 1; index < terms.size(); ++index) {
        if (!terms[index].label.empty()) {
            return false;
        }
        offset += terms[index].negated ? -terms[index].value : terms[index].value;
    }
    return offset == 0;
}

void AsmParser::handleGlobal(ptasmParser::DirectiveContext* ctx) {
    if (ctx->name() != nullptr) {
        statements.emplace_back(directive::Global{.name = declaredName(ctx->name(), "a symbol")});
    }
}

void AsmParser::handleAlign(ptasmParser::DirectiveContext* ctx) {
    if (ctx->expression() != nullptr) {
        statements.emplace_back(directive::Align{.line = ctx->getStart()->getLine(),
                                                 .terms = valueTerms(ctx->expression()),
                                                 .power = alignPower});
    }
}

void AsmParser::handleExtern(ptasmParser::DirectiveContext* ctx) {
    if (ctx->name() != nullptr) {
        statements.emplace_back(directive::Extern{.name = declaredName(ctx->name(), "a symbol")});
    }
}

// .section <name>, or the .text/.data/.bss shorthands.
void AsmParser::handleSection(ptasmParser::DirectiveContext* ctx) {
    std::string name;
    if (ctx->TEXT() != nullptr) {
        name = ".text";
    } else if (ctx->DATA() != nullptr) {
        name = ".data";
    } else if (ctx->BSS() != nullptr) {
        name = ".bss";
    } else if (ctx->sectionName() != nullptr) {
        if (ctx->sectionName()->STRING() != nullptr) {
            std::vector<std::uint8_t> const quoted = decodeStringLiteral(ctx->sectionName()->getText());
            name.assign(quoted.begin(), quoted.end());
        } else {
            name = ctx->sectionName()->getText();
        }
    }
    directive::Section section{.line = ctx->getStart()->getLine(), .name = name};
    if (ctx->directiveArgs() != nullptr) {
        sectionAttributes(ctx->directiveArgs(), section);
    }
    statements.emplace_back(std::move(section));
}

void AsmParser::handleSpace(ptasmParser::DataDirectiveContext* ctx) {
    statements.emplace_back(
        directive::Space{.line = ctx->getStart()->getLine(),
                         .terms = valueTerms(ctx->expression(0)),
                         .fill = ctx->expression().size() > 1 ? valueTerms(ctx->expression(1)) : std::vector<Term>{}});
}

std::any AsmParser::visitDirective(ptasmParser::DirectiveContext* ctx)  {
    // A directive's arguments are read by its handler; visiting them first
    // would check a name like .cfi_offset's rbx as a value.
    std::any child;
    if (ctx->dottedDirective() == nullptr && ctx->directiveArgs() == nullptr) {
        child = visitChildren(ctx);
    }
    if (ctx->ORG() != nullptr) {
        handleOrg(ctx);
    }
    if (ctx->EQU() != nullptr) {
        handleEqu(ctx);
    }
    if (ctx->SET() != nullptr) {
        handleSet(ctx);
    }
    if (ctx->GLOBAL() != nullptr) {
        handleGlobal(ctx);
    }
    if (ctx->ALIGN() != nullptr) {
        handleAlign(ctx);
    }
    if (ctx->EXTERN() != nullptr) {
        handleExtern(ctx);
    }
    if (ctx->SECTION() != nullptr || ctx->TEXT() != nullptr || ctx->DATA() != nullptr || ctx->BSS() != nullptr) {
        handleSection(ctx);
    }
    if (ctx->dottedDirective() != nullptr) {
        handleDotted(ctx->dottedDirective());
    }

return child;
}

std::any AsmParser::visitLabel(ptasmParser::LabelContext* ctx)  {
    std::string label = ctx->NUMBER() != nullptr ? numberedLabel(ctx->NUMBER()->getText())
                                                 : declaredName(ctx->name(), "a label");
    statements.emplace_back(directive::Label{.line = ctx->getStart()->getLine(), .name = label});
    return label;
}

std::any AsmParser::visitOperandList(ptasmParser::OperandListContext* ctx)  {
return visitChildren(ctx);
}

// A bare operand is a register when it is one name that is a register
// (R<n>, PC, a list name); a register anywhere else in a value is an
// error (E1.T1 decision 9). In brackets, the terms set the mode.
std::any AsmParser::visitOperand(ptasmParser::OperandContext* ctx)  {
    size_t const line = ctx->getStart()->getLine();
    if (ctx->baseMemory() != nullptr) {
        return baseMemoryOperand(ctx->baseMemory(), line);
    }
    if (ctx->memory() != nullptr) {
        Operand memory = memoryOperand(ctx->memory()->address(), Brackets::one, line);
        if (ctx->memory()->name() != nullptr) {
            memory.widthWord = ctx->memory()->name()->getText();
        }
        if (std::optional<Operand> index = indexEntry(ctx->memory()->address(), line)) {
            // As AT&T's: the base has a number part only with a displacement.
            if (memory.type == ArgType::indexed && memory.terms.empty() && memory.part.empty()) {
                memory.type = ArgType::registerIndirect;
            }
            return std::vector<Operand>{memory, *index};
        }
        return memory;
    }
    if (ctx->memoryIndirect() != nullptr) {
        return memoryOperand(ctx->memoryIndirect()->address(), Brackets::two, line);
    }
    auto data = std::any_cast<Operand>(visit(ctx->value()));
    if (data.part.empty() && data.terms.size() == 1 && !data.terms.front().negated) {
        if (std::optional<RegisterRef> const ref = registerNamed(data.terms.front().label)) {
            return registerOperand(data.terms.front().label, *ref, line);
        }
    }
    std::erase_if(data.terms, [&](const Term& term) {
        if (!registerNamed(term.label)) {
            return false;
        }
        diagnostics->error(line, "'" + term.label + "' is a register; it can't be part of a value");
        return true;
    });
    return data;
}

// disp(reg): [reg + disp], as GNU as writes it for RISC-V and OR1K (plan
// 0.2:E2.T2); (reg) is 0(reg), as GNU as reads it. Without a register
// inside it isn't an address: name(x) is the address part `name` of x
// (OR1K's lo(x)), and (x) the value x.
Operand AsmParser::baseMemoryOperand(ptasmParser::BaseMemoryContext* ctx, size_t line) {
    if (ctx->registerTerm() == nullptr && ctx->name() == nullptr) {
        return Operand{}; // `r(` cut short: the syntax error is already reported
    }
    std::string const inside = ctx->registerTerm() != nullptr ? ctx->registerTerm()->getText() : ctx->name()->getText();
    std::optional<Operand> displacement =
        ctx->value() != nullptr ? std::optional<Operand>(std::any_cast<Operand>(visit(ctx->value()))) : std::nullopt;
    std::optional<RegisterRef> const ref = registerNamed(inside);
    if (!ref) {
        Operand data;
        data.type = ArgType::immediate;
        data.terms = {Term{.label = inside}};
        if (!displacement) {
            return data;
        }
        bool const partName = displacement->part.empty() && displacement->terms.size() == 1 &&
                              !displacement->terms.front().label.empty() && !displacement->terms.front().negated;
        if (!partName) {
            diagnostics->error(line, "'" + inside + "' isn't a register, for disp(register)");
            return data;
        }
        std::string part = displacement->terms.front().label;
        std::ranges::transform(part, part.begin(), [](unsigned char character) { return std::tolower(character); });
        data.part = part;
        return data;
    }
    Operand data;
    if (ref->pc && !ref->number) {
        data.type = ArgType::relative;
    } else {
        data = registerOperand(inside, *ref, line);
        data.type = ArgType::indexed;
    }
    if (displacement) {
        rejectRegisters(displacement->terms, line);
        data.terms = displacement->terms;
        data.part = displacement->part;
    } else {
        data.terms = {Term{.value = 0}};
    }
    return data;
}

std::optional<AsmParser::RegisterRef> AsmParser::registerNamed(const std::string& text) const {
    if (text.empty()) {
        return std::nullopt;
    }
    std::string const name = toUpper(text);
    bool const numbered = name.size() > 1 && name.front() == 'R' &&
                          std::ranges::all_of(name.substr(1), [](char digit) { return digit >= '0' && digit <= '9'; });
    if (numbered) {
        RegisterRef ref;
        try {
            ref.number = std::stoi(name.substr(1));
        } catch (const std::exception&) {
            ref.number = -1; // too large for an int: reported as out of range
        }
        return ref;
    }
    if (registers != nullptr) {
        for (size_t index = 0; index < registers->size(); ++index) {
            const Register& entry = (*registers)[index];
            // A register in a space is a name like any other here: the
            // assembler reads it as the register where a form takes its
            // space (plan 0.2:E1.A5).
            if (entry.space.empty() && !entry.hidden && toUpper(entry.name) == name) {
                return RegisterRef{.number = entry.number,
                                   .entry = static_cast<uint16_t>(index),
                                   .pc = entry.role == "pc"};
            }
        }
    }
    if (name == "PC") {
        return RegisterRef{.pc = true};
    }
    return std::nullopt;
}

Operand AsmParser::registerOperand(const std::string& text, const RegisterRef& ref, size_t line) {
    Operand data;
    data.type = ArgType::reg;
    data.label = text;
    data.regEntry = ref.entry;
    if (!ref.number) {
        diagnostics->error(line, "'" + text + "' is the program counter; here it isn't a general register");
    } else {
        data.value = *ref.number;
    }
    return data;
}

// A bracketed operand's terms, sorted: the registers in it, its numbers
// and labels (each with its sign), and its address part.
void AsmParser::collectAddress(ptasmParser::AddressContext* address, size_t line, AddressTerms& terms) {
    bool minus = false;
    for (antlr4::tree::ParseTree* child : address->children) {
        auto* const term = dynamic_cast<ptasmParser::AddressTermContext*>(child);
        if (term == nullptr) {
            std::string const text = child == nullptr ? std::string() : child->getText();
            if (text == "+" || text == "-") {
                minus = text == "-";
            }
            continue;
        }
        addAddressTerm(term, minus != hasMinusOperator(term), line, terms);
        minus = false;
    }
}

// index * scale, or, when the name isn't a register, a formula: [rbp + N*4].
void AsmParser::addScaledTerm(ptasmParser::ScaledTermContext* scaled, bool negated, size_t line, AddressTerms& terms) {
    Term const index = termOf(scaled->registerTerm(), scaled->name(), nullptr);
    std::optional<RegisterRef> const ref = registerNamed(index.label);
    if (!ref) {
        auto known = formulaByNode.find(scaled);
        if (known == formulaByNode.end()) {
            Term const factor = std::any_cast<Term>(visit(scaled->number()));
            Formula product{.op = "*", .operands = {leafFormula(index, line), leafFormula(factor, line)}};
            known = formulaByNode.emplace(scaled, defineFormula(std::move(product), line)).first;
        }
        terms.values.push_back(Term{.label = known->second, .negated = negated});
        ++terms.plainTerms;
        return;
    }
    if (negated || terms.index) {
        diagnostics->error(line, "a scale multiplies one index register, added: [base + index * scale]");
        return;
    }
    terms.index = {*ref, index.label};
    terms.scale = std::any_cast<Term>(visit(scaled->number()));
}

void AsmParser::addAddressTerm(ptasmParser::AddressTermContext* term, bool negated, size_t line,
                               AddressTerms& terms) {
    if (term->addressPart() != nullptr || term->nameSuffix() != nullptr) {
        auto const written = std::any_cast<Operand>(
            term->addressPart() != nullptr ? visit(term->addressPart()) : visit(term->nameSuffix()));
        if (!terms.part.empty()) {
            diagnostics->error(line, "an operand holds one address part");
        }
        terms.part = written.part;
        for (Term value : written.terms) {
            value.negated = terms.values.empty() && negated ? !value.negated : value.negated;
            terms.values.push_back(value);
        }
        return;
    }
    if (ptasmParser::ScaledTermContext* scaled = term->scaledTerm()) {
        addScaledTerm(scaled, negated, line, terms);
        return;
    }
    ptasmParser::AddressFormulaContext* written = term->addressFormula();
    bool const leaf = written == nullptr || written->name() != nullptr || written->number() != nullptr;
    if (!leaf) {
        auto known = formulaByNode.find(written);
        if (known == formulaByNode.end()) {
            known = formulaByNode.emplace(written, defineFormula(formulaOf(written), line)).first;
        }
        terms.values.push_back(Term{.label = known->second, .negated = negated});
        ++terms.plainTerms;
        return;
    }
    Term value = written != nullptr ? termOf(nullptr, written->name(), written->number())
                                    : termOf(term->registerTerm(), nullptr, nullptr);
    if (std::optional<RegisterRef> const ref = registerNamed(value.label)) {
        if (negated) {
            diagnostics->error(line, "'" + value.label + "' is a register; it can't be subtracted");
        }
        terms.registers.emplace_back(*ref, value.label);
        return;
    }
    value.negated = negated;
    terms.values.push_back(value);
    ++terms.plainTerms;
}

// The mode, from which of the terms are registers.
Operand AsmParser::memoryOperand(ptasmParser::AddressContext* address, Brackets brackets, size_t line) {
    AddressTerms terms;
    collectAddress(address, line, terms);
    bool const indirect = brackets == Brackets::two;
    if (!terms.part.empty() && terms.plainTerms > 0) {
        diagnostics->error(line, "an address part can't be added to other numbers in one operand");
    }
    if (terms.registers.size() == 2 && !terms.index) { // [rdi + rcx]: the second is the index, scale 1
        terms.index = terms.registers.back();
        terms.registers.pop_back();
    }
    if (terms.registers.size() > 1) {
        diagnostics->error(line, "too many registers in one operand: [base + index * scale + displacement]");
    }
    Operand data;
    if (terms.registers.empty()) {
        if (indirect) {
            diagnostics->error(line, "[[...]] needs a register or PC inside");
        }
        data.type = ArgType::direct;
    } else if (const auto& [ref, text] = terms.registers.front(); ref.pc && !ref.number) {
        if (terms.values.empty()) {
            diagnostics->error(line, "'[" + text + "]' needs a distance: [" + text + " + 0]");
        }
        data.type = indirect ? ArgType::relativeIndirect : ArgType::relative;
    } else {
        data = registerOperand(text, ref, line);
        if (terms.values.empty() && terms.part.empty()) {
            if (indirect) {
                diagnostics->error(line, "[[" + text + "]] isn't an addressing mode; [[" + text + " + 0]] is");
            }
            data.type = ArgType::registerIndirect;
        } else {
            data.type = indirect ? ArgType::indexedIndirect : ArgType::indexed;
        }
    }
    data.terms = std::move(terms.values);
    data.part = std::move(terms.part);
    return data;
}

// The index register and scale of an Intel memory operand, as AT&T's
// second entry (visitAttScaledIndex): nothing without one.
std::optional<Operand> AsmParser::indexEntry(ptasmParser::AddressContext* address, size_t line) {
    AddressTerms terms;
    Diagnostics* const saved = diagnostics;
    std::ostringstream quiet;
    Diagnostics silent(quiet); // collectAddress already reported, for memoryOperand
    diagnostics = &silent;
    collectAddress(address, line, terms);
    diagnostics = saved;
    if (terms.registers.size() == 2 && !terms.index) {
        terms.index = terms.registers.back();
    }
    if (!terms.index) {
        return std::nullopt;
    }
    Operand index = registerOperand(terms.index->second, terms.index->first, line);
    index.type = ArgType::indexed;
    index.terms = {terms.scale};
    return index;
}

// A register, name or number term as a Term.
Term AsmParser::termOf(ptasmParser::RegisterTermContext* registerTerm, ptasmParser::NameContext* name,
                       ptasmParser::NumberContext* number) {
    if (registerTerm != nullptr) {
        return std::any_cast<Term>(visit(registerTerm));
    }
    if (name != nullptr) {
        return std::any_cast<Term>(visit(name));
    }
    return std::any_cast<Term>(visit(number));
}

std::any AsmParser::visitRegisterTerm(ptasmParser::RegisterTermContext* ctx) {
    return Term{.label = ctx->getText(), .value = 0};
}

bool AsmParser::hasMinusOperator(antlr4::ParserRuleContext* ctx) {
    return std::ranges::any_of(ctx->children, [](antlr4::tree::ParseTree* child) {
        return dynamic_cast<antlr4::tree::TerminalNode*>(child) != nullptr && child->getText() == "-";
    });
}

std::any AsmParser::visitValue(ptasmParser::ValueContext* ctx) {
    if (ctx->addressPart() != nullptr) {
        return visit(ctx->addressPart());
    }
    if (ctx->suffixPart() != nullptr) {
        return visit(ctx->suffixPart());
    }
    return visit(ctx->expression());
}

// [rip + sym@GOTPCREL]: as sym@GOTPCREL, inside brackets.
std::any AsmParser::visitNameSuffix(ptasmParser::NameSuffixContext* ctx) {
    Operand data;
    data.type = ArgType::immediate;
    data.terms.push_back(std::any_cast<Term>(visit(ctx->name(0))));
    std::string part = ctx->name(1)->getText();
    std::ranges::transform(part, part.begin(), [](unsigned char character) { return std::tolower(character); });
    data.part = "@" + part;
    return data;
}

// sym@PLT: the part is "@plt", lower case as %hi's is.
std::any AsmParser::visitSuffixPart(ptasmParser::SuffixPartContext* ctx) {
    auto data = std::any_cast<Operand>(visit(ctx->expression()));
    std::string part = ctx->name()->getText();
    std::ranges::transform(part, part.begin(), [](unsigned char character) { return std::tolower(character); });
    data.part = "@" + part;
    return data;
}

std::any AsmParser::visitAddressPart(ptasmParser::AddressPartContext* ctx) {
    auto data = std::any_cast<Operand>(visit(ctx->expression()));
    std::string part = ctx->name()->getText();
    std::ranges::transform(part, part.begin(), [](unsigned char character) { return std::tolower(character); });
    bool const percent = !ctx->children.empty() && ctx->children.front()->getText() == "%";
    data.part = (percent ? "%" : "") + part;
    return data;
}

void AsmParser::addDataSlots(int slotBytes, bool addressSlot, const std::vector<Operand>& items, size_t line) {
    size_t const size = items.size() * static_cast<size_t>(slotBytes);
    Statement const data{.kind = Data{.slotBytes = slotBytes, .addressSlot = addressSlot, .operands = items},
                         .address = 0,
                         .size = size,
                         .bytes = std::vector<std::uint8_t>(size, 0),
                         .lineNumber = line};
    statements.emplace_back(data);
}

std::any AsmParser::visitExpression(ptasmParser::ExpressionContext* ctx)  {
    Operand data;
    data.type = ArgType::immediate;
    collectTerms(ctx, false, data.terms);
    return data;
}

// `.`: the address of the line it is on (plan 0.2:E2.T2), as a label
// placed there, once per node, named so no source can name it.
bool AsmParser::isHere(ptasmParser::ExpressionContext* ctx) {
    return ctx->children.size() == 1 && ctx->getText() == ".";
}

std::string AsmParser::hereLabel(ptasmParser::ExpressionContext* ctx) {
    if (auto const known = formulaByNode.find(ctx); known != formulaByNode.end()) {
        return known->second;
    }
    std::string name = ".Lhere@" + std::to_string(++formulas);
    statements.emplace_back(directive::Label{.line = ctx->getStart()->getLine(), .name = name});
    formulaByNode.emplace(ctx, name);
    return name;
}

namespace {
// "007" and "7" are one numbered label, as GNU as reads them.
std::string labelNumber(const std::string& digits) {
    size_t const first = digits.find_first_not_of('0');
    return first == std::string::npos ? "0" : digits.substr(first);
}
} // namespace

std::string AsmParser::numberedLabel(const std::string& number) {
    std::string const digits = labelNumber(number);
    return ".L" + digits + "@" + std::to_string(++numberedLabels[digits]);
}

// 1b: the latest "1:" so far; 1f: the next one, whichever label that is.
// A node is visited once per line, before any later label.
std::string AsmParser::labelReference(antlr4::tree::TerminalNode* reference) {
    std::string const text = reference->getText();
    std::string const digits = labelNumber(text.substr(0, text.size() - 1));
    bool const backward = std::tolower(static_cast<unsigned char>(text.back())) == 'b';
    size_t const defined = numberedLabels.contains(digits) ? numberedLabels.at(digits) : 0;
    if (backward && defined == 0) {
        diagnostics->error(reference->getSymbol()->getLine(), "'" + text + "': no label " + digits + " before it");
        return "";
    }
    return ".L" + digits + "@" + std::to_string(backward ? defined : defined + 1);
}

// The operator token of an expression node: its terminal child other
// than spaces and parentheses; empty for a leaf or parentheses.
std::string AsmParser::operatorOf(antlr4::ParserRuleContext* ctx) {
    for (antlr4::tree::ParseTree* child : ctx->children) {
        if (auto* token = dynamic_cast<antlr4::tree::TerminalNode*>(child)) {
            std::string const text = token->getText();
            if (text != "(" && text != ")" && token->getSymbol()->getType() != ptasmParser::WS) {
                return text;
            }
        }
    }
    return "";
}

// NOLINTBEGIN(misc-no-recursion): expressions nest.
// Left to right, so the terms keep source order; a minus flips the sign
// of everything it covers, through parentheses: -(a - b) is -a + b.
void AsmParser::collectTerms(ptasmParser::ExpressionContext* ctx, bool negated, std::vector<Term>& terms) {
    if (isHere(ctx)) {
        terms.push_back(Term{.label = hereLabel(ctx), .negated = negated});
        return;
    }
    if (ctx->LABEL_REF() != nullptr) {
        terms.push_back(Term{.label = labelReference(ctx->LABEL_REF()), .negated = negated});
        return;
    }
    if (ctx->name() != nullptr || ctx->number() != nullptr || ctx->registerTerm() != nullptr) {
        Term term = termOf(ctx->registerTerm(), ctx->name(), ctx->number());
        term.negated = negated;
        terms.push_back(term);
        return;
    }
    std::vector<ptasmParser::ExpressionContext*> const operands = ctx->expression();
    std::string const operation = operatorOf(ctx);
    if (operation.empty() && operands.size() == 1) { // ( ... )
        collectTerms(operands.front(), negated, terms);
        return;
    }
    if ((operation == "+" || operation == "-") && operands.size() == 1) {
        collectTerms(operands.front(), negated != (operation == "-"), terms);
        return;
    }
    if ((operation == "+" || operation == "-") && operands.size() == 2) {
        collectTerms(operands[0], negated, terms);
        collectTerms(operands[1], negated != (operation == "-"), terms);
        return;
    }
    terms.push_back(Term{.label = defineFormula(ctx), .negated = negated});
}

Formula AsmParser::leafFormula(const Term& term, size_t line) {
    if (!term.label.empty() && registerNamed(term.label)) {
        diagnostics->error(line, "'" + term.label + "' is a register; it can't be in a formula");
        return Formula{};
    }
    return Formula{.name = term.label, .value = term.value};
}

Formula AsmParser::formulaOf(ptasmParser::AddressFormulaContext* ctx) {
    if (ctx->name() != nullptr || ctx->number() != nullptr) {
        return leafFormula(termOf(nullptr, ctx->name(), ctx->number()), ctx->getStart()->getLine());
    }
    if (ctx->expression() != nullptr) {
        return formulaOf(ctx->expression());
    }
    std::vector<ptasmParser::AddressFormulaContext*> const operands = ctx->addressFormula();
    std::string const operation = operatorOf(ctx);
    Formula formula{.op = operands.size() == 1 ? "u" + operation : operation};
    for (ptasmParser::AddressFormulaContext* operand : operands) {
        formula.operands.push_back(formulaOf(operand));
    }
    return formula;
}

Formula AsmParser::formulaOf(ptasmParser::ExpressionContext* ctx) {
    if (isHere(ctx)) {
        return Formula{.name = hereLabel(ctx)};
    }
    if (ctx->LABEL_REF() != nullptr) {
        return Formula{.name = labelReference(ctx->LABEL_REF())};
    }
    if (ctx->name() != nullptr || ctx->number() != nullptr || ctx->registerTerm() != nullptr) {
        return leafFormula(termOf(ctx->registerTerm(), ctx->name(), ctx->number()), ctx->getStart()->getLine());
    }
    std::vector<ptasmParser::ExpressionContext*> const operands = ctx->expression();
    std::string const operation = operatorOf(ctx);
    if (operation.empty()) {
        return formulaOf(operands.front());
    }
    Formula formula{.op = operands.size() == 1 ? "u" + operation : operation};
    for (ptasmParser::ExpressionContext* operand : operands) {
        formula.operands.push_back(formulaOf(operand));
    }
    return formula;
}

// NOLINTEND(misc-no-recursion)

std::string AsmParser::defineFormula(ptasmParser::ExpressionContext* ctx) {
    if (auto const known = formulaByNode.find(ctx); known != formulaByNode.end()) {
        return known->second;
    }
    std::string name = defineFormula(formulaOf(ctx), ctx->getStart()->getLine());
    formulaByNode.emplace(ctx, name);
    return name;
}

std::string AsmParser::defineFormula(Formula formula, size_t line) {
    std::string name = "formula@" + std::to_string(++formulas);
    statements.emplace_back(directive::Equ{
        .line = line, .name = name, .formula = std::make_shared<const Formula>(std::move(formula))});
    return name;
}

// AT&T addressing modes: the register in each is an attReg (%R5, %PC,
// %name), resolved as Intel's bare name is; only the shape around it
// differs per mode.

// %name: a register, by the same rule as Intel's bare name (E1.T1
// decision 7); an unknown name is an error.
std::any AsmParser::visitAttReg(ptasmParser::AttRegContext* ctx) {
    std::string const text = ctx->getText().substr(1);
    size_t const line = ctx->getStart()->getLine();
    std::optional<RegisterRef> const ref = registerNamed(text);
    if (!ref) {
        diagnostics->error(line, "'%" + text + "' isn't a register");
        Operand data;
        data.type = ArgType::reg;
        data.label = text;
        return data;
    }
    if (ref->pc && !ref->number) {
        Operand data; // the pc: only disp(%pc) uses it
        data.type = ArgType::relative;
        data.label = text;
        return data;
    }
    return registerOperand(text, *ref, line);
}

std::any AsmParser::visitAttRegister(ptasmParser::AttRegisterContext* ctx)  {
    auto data = std::any_cast<Operand>(visit(ctx->attReg()));
    if (data.type == ArgType::relative) {
        diagnostics->error(ctx->getStart()->getLine(), "'%" + data.label + "' is the program counter; use it as disp(%" + data.label + ")");
        data.type = ArgType::reg;
    }
    return data;
}

std::any AsmParser::visitAttRegisterIndirect(ptasmParser::AttRegisterIndirectContext* ctx)  {
    auto data = std::any_cast<Operand>(visit(ctx->attReg()));
    if (data.type == ArgType::relative) {
        diagnostics->error(ctx->getStart()->getLine(), "(%" + data.label + ") needs a distance: 0(%" + data.label + ")");
    }
    data.type = ArgType::registerIndirect;
    return data;
}

std::any AsmParser::visitAttImmediate(ptasmParser::AttImmediateContext* ctx)  {
    // "$imm" -> immediate. The shared `immediate` rule does the real
    // work (name/number/+-expression); this just overrides the type, as
    // Intel's visitDirect does for its bracketed form.
    auto data = std::any_cast<Operand>(visit(ctx->value()));
    data.type = ArgType::immediate;
    return data;
}

std::any AsmParser::visitAttDisplacement(ptasmParser::AttDisplacementContext* ctx)  {
    return visit(ctx->value());
}

std::any AsmParser::visitAttIndexed(ptasmParser::AttIndexedContext* ctx)  {
    // "disp(%base)" -> indexed -- same Operand shape as Intel's own
    // visitIndexed (register in value, displacement in terms),
    // just a different textual shape (displacement before the parens,
    // not inside brackets with the register).
    // With the program counter, "disp(%rip)" is relative, the same Operand
    // as Intel's [RIP + disp].
    auto data = std::any_cast<Operand>(visit(ctx->attReg()));
    auto const displacement = std::any_cast<Operand>(visit(ctx->attDisplacement()));
    if (data.type == ArgType::relative) {
        Operand relative;
        relative.terms = displacement.terms;
        relative.part = displacement.part;
        relative.type = ArgType::relative;
        return relative;
    }
    data.terms = displacement.terms;
    data.part = displacement.part;
    data.type = ArgType::indexed;
    return data;
}

// "*%reg": the register's value, a jump's or call's target, as GAS and
// llvm-mc read it; "*mem": the target is loaded from memory. A vector,
// as visitAttOperand returns.
std::any AsmParser::visitAttIndirectTarget(ptasmParser::AttIndirectTargetContext* ctx)  {
    if (ctx->attScaledIndex() != nullptr) {
        return visit(ctx->attScaledIndex());
    }
    if (ctx->attIndexed() != nullptr) {
        return std::vector<Operand>{std::any_cast<Operand>(visit(ctx->attIndexed()))};
    }
    if (ctx->attRegisterIndirect() != nullptr) {
        return std::vector<Operand>{std::any_cast<Operand>(visit(ctx->attRegisterIndirect()))};
    }
    auto data = std::any_cast<Operand>(visit(ctx->attReg()));
    data.type = ArgType::reg;
    return std::vector<Operand>{data};
}

std::any AsmParser::visitAttScaledIndex(ptasmParser::AttScaledIndexContext* ctx)  {
    // "disp(%base, %index, scale)" -- two Operand from one textual
    // operand: base+displacement reuses ArgType::indexed as
    // visitAttIndexed does; index+scale reuses the same shape, carrying
    // the raw scale (1/2/4/8) in terms -- Encoder::writeField does the
    // log2. Returned as a std::vector<Operand>; see visitAttOperand.
    // With no displacement the base has no number part, so the scale is
    // the operand's num1 (mode [reg + reg * imm]); with no scale it is 1.
    auto base = std::any_cast<Operand>(visit(ctx->attReg(0)));
    if (ctx->attDisplacement() != nullptr) {
        auto const displacement = std::any_cast<Operand>(visit(ctx->attDisplacement()));
        base.terms = displacement.terms;
        base.part = displacement.part;
        base.type = ArgType::indexed;
    } else {
        base.type = ArgType::registerIndirect;
    }

    auto indexAndScale = std::any_cast<Operand>(visit(ctx->attReg(1)));
    indexAndScale.terms = {ctx->number() != nullptr ? std::any_cast<Term>(visit(ctx->number()))
                                                    : Term{.label = {}, .value = 1}};
    indexAndScale.type = ArgType::indexed;

    return std::vector<Operand>{base, indexAndScale};
}

std::any AsmParser::visitAttOperand(ptasmParser::AttOperandContext* ctx)  {
    // Returns std::vector<Operand>, not a bare Operand like every other
    // argument-producing visit method in this file -- the one AT&T
    // mode (visitAttScaledIndex) that needs two Operand entries from
    // one syntactic operand has nowhere else to put the second one;
    // wrapping *every* alternative's result the same way, rather than
    // only the scaled-index one, keeps visitAttInstruction's own
    // flattening loop (below) uniform regardless of which alternative
    // actually matched.
    if (ctx->attScaledIndex() != nullptr) {
        return visit(ctx->attScaledIndex()); // already a vector
    }
    if (ctx->attIndirectTarget() != nullptr) {
        return visit(ctx->attIndirectTarget()); // a vector too
    }
    if (ctx->value() != nullptr) {
        // Bare, no sigil/parens/comma -- AT&T's direct-address form.
        // The same shared `immediate` rule Intel's bare operand uses,
        // but the meaning depends on which entry point's tree reached
        // it: ArgType::direct here, ArgType::immediate there.
        // attArgument/argument are separate rule trees, so there is no
        // grammar-level ambiguity.
        auto data = std::any_cast<Operand>(visit(ctx->value()));
        data.type = ArgType::direct;
        return std::vector<Operand>{data};
    }
    // Every other alternative already returns a single Operand of its
    // own (visitAttRegister/visitAttImmediate/
    // visitAttIndirectTarget/visitAttIndexed/visitAttRegisterIndirect) --
    // visitChildren dispatches to whichever one actually matched, same
    // as Intel's own trivial visitOperand already does.
    return std::vector<Operand>{std::any_cast<Operand>(visitChildren(ctx))};
}

std::any AsmParser::visitAttOperandList(ptasmParser::AttOperandListContext* ctx)  {
return visitChildren(ctx);
}

std::any AsmParser::visitAttInstruction(ptasmParser::AttInstructionContext* ctx)  {
    std::string label;
    if (ctx->label() != nullptr) {
        label = std::any_cast<std::string>(visit(ctx->label()));
    }
    std::string mnemonic = "NONE";
    if (ctx->mnemonic() != nullptr) {
        mnemonic = std::any_cast<std::string>(visit(ctx->mnemonic()));
    }
    int const address = 0;
    size_t const instructionSize = 0; // filled in later, based on the opcode
    std::vector<std::uint8_t> const data;

    // AT&T's operand order is src, dst -- the reverse of the Intel
    // order Assembler and the Encoder are built against -- so it is reversed here,
    // per syntactic operand and before a scaled-index operand expands
    // to two Operand, so its base/index pair keeps its order.
    //
    // maxOperands limits written terms, not the flattened Operand list.
    auto const& parsedArgs = ctx->attOperandList()->attOperand();
    if (std::cmp_greater(parsedArgs.size(), maxOperands)) {
        diagnostics->error(ctx->getStart()->getLine(),
                                       "'" + mnemonic + "' has " + std::to_string(parsedArgs.size()) +
                                           " operands; this CPU allows at most " + std::to_string(maxOperands) +
                                           " (maxOperands)");
    }
    std::vector<Operand> flattenedArgs;
    size_t position = 0;
    for (auto it = parsedArgs.rbegin(); it != parsedArgs.rend(); ++it, ++position) {
        auto expanded = std::any_cast<std::vector<Operand>>(visit(*it));
        // Both of a scaled-index operand's two entries (base+displacement,
        // index+scale) share its position.
        for (Operand& expandedArg : expanded) {
            expandedArg.operand = position;
        }
        flattenedArgs.insert(flattenedArgs.end(), expanded.begin(), expanded.end());
    }
    // A scaled-index term expands to two Operand, so the list can be
    // longer than maxOperands even when the term count is within it.
    std::vector<Operand> const& args = flattenedArgs;

    Statement const line{.kind = Instruction{.mnemonic = mnemonic, .operands = args},
                       .address = address,
                       .size = instructionSize,
                       .bytes = data,
                       .lineNumber = statementLine(ctx)};
    if (verbose) {
        statements.emplace_back(directive::Trace{.text = "#" + ctx->parent->getText()});
    }
    statements.emplace_back(line);
    return "MARK";
}

std::any AsmParser::visitString_(ptasmParser::String_Context* ctx)  {
return visitChildren(ctx);
}

std::any AsmParser::visitName(ptasmParser::NameContext* ctx)  {
    return Term{.label = ctx->getText(), .value = 0};
}

std::any AsmParser::visitNumber(ptasmParser::NumberContext* ctx)  {
    // strtoull (unsigned) into uint64_t, then reinterpret as int64_t --
    // not strtol/strtoll into a signed type. strtol's long is only 32-bit
    // on some platforms (e.g. Windows) even in a 64-bit build, silently
    // reintroducing the truncation this widening exists to avoid; and
    // strtoll (signed) *saturates* at LLONG_MAX for anything in the upper
    // half of the 64-bit unsigned range (e.g. 0xFFFFFFFFFFFFFFFF) instead
    // of wrapping to the correct bit pattern -- the same class of bug the
    // rest of this codebase avoids by treating values as bit patterns
    // (see Encoder::writeField's own uint64_t reinterpretation), not true
    // signed magnitudes. The uint64_t->int64_t cast is well-defined
    // (two's complement) since C++20 ([conv.integral]).
    // IF we need to support larger CPUs on smaller hosts use
    //  Shift-and-Add-Radix to make a vector of bytes.
    uint64_t rawValue = 0;
    char* endPtr = nullptr; // NOLINT(misc-const-correctness) -- strtoull requires char**, not const char**
    errno = 0;
    if (ctx->BYTE() != nullptr) {
        rawValue = std::strtoull(ctx->BYTE()->getText().c_str(), &endPtr, kHexBase);
    }
    if (ctx->HEX() != nullptr) {
        rawValue = std::strtoull(ctx->HEX()->getText().c_str(), &endPtr, kHexBase);
    }
    if (ctx->NUMBER() != nullptr) {
        rawValue = std::strtoull(ctx->NUMBER()->getText().c_str(), &endPtr, kDecimalBase);
    }
    if (errno == ERANGE) {
        diagnostics->error(ctx->getStart()->getLine(),
                                       "number '" + ctx->getText() + "' does not fit in 64 bits");
    }
    return Term{.label = "", .value = static_cast<int64_t>(rawValue)};
}

std::any AsmParser::visitMnemonic(ptasmParser::MnemonicContext* ctx)  {
    std::string mnemonic = std::string(ctx->NAME()->getText());
    mnemonic = toUpper(mnemonic);
return mnemonic;
}

namespace {

// One escape after a backslash index content[index - 1]: its byte, and `index` left
// on its last character.
std::uint8_t decodeEscape(const std::string& content, std::size_t& index) {
    constexpr int kOctalDigits = 3;
    constexpr unsigned kOctalBase = 8;
    auto const isOctal = [](char digit) { return digit >= '0' && digit <= '7'; };
    auto const isHex = [](char digit) { return std::isxdigit(static_cast<unsigned char>(digit)) != 0; };
    char const escaped = content[index];
    if (isOctal(escaped)) {
        unsigned value = 0;
        for (int digits = 0; digits < kOctalDigits && index < content.size() && isOctal(content[index]); ++digits, ++index) {
            value = (value * kOctalBase) + static_cast<unsigned>(content[index] - '0');
        }
        --index;
        return static_cast<std::uint8_t>(value);
    }
    if ((escaped == 'x' || escaped == 'X') && index + 1 < content.size() && isHex(content[index + 1])) {
        unsigned value = 0;
        while (index + 1 < content.size() && isHex(content[index + 1])) {
            ++index;
            std::string const digit(1, content[index]);
            value = (value * kHexBase) + static_cast<unsigned>(std::stoul(digit, nullptr, kHexBase));
        }
        return static_cast<std::uint8_t>(value);
    }
    static const std::map<char, char> kEscapes = {{'n', '\n'}, {'t', '\t'}, {'r', '\r'}, {'b', '\b'},
                                                  {'f', '\f'}, {'v', '\v'}, {'a', '\a'}};
    auto const named = kEscapes.find(escaped);
    return static_cast<std::uint8_t>(named != kEscapes.end() ? named->second : escaped);
}

} // namespace

std::vector<std::uint8_t> AsmParser::decodeStringLiteral(const std::string& rawMatchedText) {
    std::vector<std::uint8_t> data;
    if (rawMatchedText.size() < 2) {
        return data;
    }
    // Strip the surrounding quote characters the STRING token's raw text
    // always includes.
    std::string const content = rawMatchedText.substr(1, rawMatchedText.size() - 2);
    for (std::size_t i = 0; i < content.size(); ++i) {
        if (content[i] != '\\' || i + 1 == content.size()) {
            data.push_back(static_cast<std::uint8_t>(content[i]));
            continue;
        }
        ++i;
        data.push_back(decodeEscape(content, i));
    }
    return data;
}

// .BYTE of numbers only: the bytes themselves, known now; false, adding
// nothing, if an item names a label (a data slot then, resolved later).
bool AsmParser::addConstantBytes(const std::vector<Operand>& items, size_t line) {
    std::vector<std::uint8_t> data;
    constexpr int64_t kLowest = -128;
    constexpr int64_t kHighest = 255;
    for (const Operand& item : items) {
        int64_t value = 0;
        for (const Term& term : item.terms) {
            if (!term.label.empty()) {
                return false;
            }
            value += term.negated ? -term.value : term.value;
        }
        if (value < kLowest || value > kHighest) {
            diagnostics->error(line, ".BYTE value " + std::to_string(value) + " doesn't fit in a byte");
        }
        data.push_back(static_cast<std::uint8_t>(value));
    }
    statements.emplace_back(Statement{.kind = Bytes{}, .address = 0, .size = data.size(), .bytes = data,
                                      .lineNumber = line});
    return true;
}

std::any AsmParser::visitDataDirective(ptasmParser::DataDirectiveContext* ctx)  {
    if (ctx->SPACE() != nullptr) {
        handleSpace(ctx);
        return nullptr;
    }
    if (ctx->STRING() != nullptr) {
        std::vector<std::uint8_t> data = decodeStringLiteral(ctx->STRING()->toString());
        if (ctx->DATA_STRINGZ() != nullptr) {
            data.push_back(0); // .ASCIZ: auto-terminated, unlike .ASCII
        }
        Statement const line{.kind = Bytes{},
                           .address = 0,
                           .size = data.size(),
                           .bytes = data,
                           .lineNumber = statementLine(ctx)};
        statements.emplace_back(line);
    }
    else if (ctx->expressionList() != nullptr) {
        // .WORD/.LONG/.INT/.QUAD/.ADDR: one slot per expression, each an
        // operand resolved and written with the instructions' operands
        // (Assembler::processImmediates, Encoder::encodeData), so labels
        // may refer forward.
        constexpr int kWordBytes = 2;
        constexpr int kLongBytes = 4;
        constexpr int kQuadBytes = 8;
        int slotBytes = addressSlotBytes;
        if (ctx->DATA_BYTE() != nullptr) {
            slotBytes = 1;
        }
        else if (ctx->DATA_WORD() != nullptr) {
            slotBytes = wordSlotBytes;
        }
        else if (ctx->DATA_SHORT() != nullptr) {
            slotBytes = kWordBytes;
        }
        else if (ctx->DATA_LONG() != nullptr) {
            slotBytes = kLongBytes;
        }
        else if (ctx->DATA_QUAD() != nullptr) {
            slotBytes = kQuadBytes;
        }
        std::vector<Operand> items;
        for (ptasmParser::ExpressionContext* itemCtx : ctx->expressionList()->expression()) {
            auto item = std::any_cast<Operand>(visitExpression(itemCtx));
            rejectRegisters(item.terms, itemCtx->getStart()->getLine());
            items.push_back(std::move(item));
        }
        // .ADDR's slot may be a byte too, but its values are checked as addresses.
        if (slotBytes == 1 && ctx->DATA_ADDR() == nullptr && addConstantBytes(items, statementLine(ctx))) {
            return nullptr;
        }
        addDataSlots(slotBytes, ctx->DATA_ADDR() != nullptr, items, statementLine(ctx));
    }
return visitChildren(ctx);
}

