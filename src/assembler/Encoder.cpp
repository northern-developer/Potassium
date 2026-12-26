#include "ptasm/assembler/Encoder.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"

#include <algorithm>
#include <bit>
#include <bitset>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

// The Operand holding an operand's register or number "regN"/"numN":
// the Nth of that operand's Operand that carries one.
const Operand* operandPart(const Statement& line, const ptasm::OperandPart& part) {
    bool const wantRegister = part.part.starts_with("reg");
    int remaining = part.part.back() - '0';
    for (const Operand& arg : instructionOf(line)->operands) {
        if (arg.type == ArgType::none || std::cmp_not_equal(arg.operand, part.position)) {
            continue;
        }
        ArgAxes const axes = classifyArgType(arg.type);
        if ((wantRegister ? axes.hasReg : axes.hasVal) && --remaining == 0) {
            return &arg;
        }
    }
    return nullptr;
}

// [pc + 5] with a constant is the displacement 5, as GNU as and llvm-mc
// read 5(%rip) (the user, 2026-11-21); a label is its distance.
bool isDisplacement(const Operand& arg) {
    return !arg.symbolRef && (arg.type == ArgType::relative || arg.type == ArgType::relativeIndirect);
}

// A field as the machine file names it: the copy a form without its
// optional byte uses (InstructionSet::addShortForm) is "<field>~short".
std::string shownField(const std::string& name) {
    return name.ends_with("~short") ? name.substr(0, name.size() - std::string_view("~short").size()) : name;
}

std::string replaceText(std::string text, std::string_view from, std::string_view replacement) {
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + replacement.size())) {
        text.replace(at, from.size(), replacement);
    }
    return text;
}

} // namespace

namespace {

// Folds forms that differ only in imm/local/reloc back into the `|`
// shorthand, word by word, so a message lists "[pc + imm|local|reloc], reg"
// once.
// A form split into runs of letters and runs of everything else.
std::vector<std::string> formTokens(const std::string& form) {
    std::vector<std::string> parts;
    for (char const character : form) {
        bool const isWord = std::isalpha(static_cast<unsigned char>(character)) != 0;
        if (parts.empty() || isWord != (std::isalpha(static_cast<unsigned char>(parts.back().back())) != 0)) {
            parts.emplace_back();
        }
        parts.back() += character;
    }
    return parts;
}

std::vector<std::string> acceptedForms(const std::vector<std::string>& forms) {
    std::vector<std::string> order;
    std::map<std::string, std::vector<std::vector<std::string>>> variants; // numbers as "imm" -> each form's tokens
    for (const std::string& form : forms) {
        std::string const key = replaceText(replaceText(form, "local", "imm"), "reloc", "imm");
        if (!variants.contains(key)) {
            order.push_back(key);
        }
        variants[key].push_back(formTokens(form));
    }
    std::vector<std::string> result;
    for (const std::string& key : order) {
        const auto& group = variants[key];
        std::string text;
        for (size_t index = 0; index < group.front().size(); ++index) {
            std::vector<std::string> words;
            for (const auto& variant : group) {
                if (std::ranges::find(words, variant[index]) == words.end()) {
                    words.push_back(variant[index]);
                }
            }
            for (size_t word = 0; word < words.size(); ++word) {
                text += (word == 0 ? "" : "|") + words[word];
            }
        }
        result.push_back(text);
    }
    return result;
}

} // namespace

const ptasm::Encoding* Encoder::findEncoding(const std::string& mnemonic, const ptasm::Form& form) const {
    const ptasm::Encoding* encoding = cpu->isa().find(mnemonic, form);
    if (encoding == nullptr) {
        ptasm::Form const relocated = ptasm::replaceWord(form, ptasm::Word::local, ptasm::Word::reloc);
        if (relocated != form) {
            encoding = cpu->isa().find(mnemonic, relocated);
        }
    }
    return encoding;
}

// For a form a line's widths and values haven't chosen yet (AT&T's bare
// operands): any of the instruction's forms it could match.
const ptasm::Encoding* Encoder::findAnyEncoding(const std::string& mnemonic, const ptasm::Form& form) const {
    const ptasm::Encoding* encoding = findEncoding(mnemonic, form);
    if (encoding == nullptr && usesWidths()) {
        if (const ptasm::Form* matched = matchForm(mnemonic, form, static_cast<const Instruction*>(nullptr))) {
            encoding = cpu->isa().find(mnemonic, *matched);
        }
    }
    return encoding;
}

const ptasm::Encoding* Encoder::actualEncoding(const ptasm::Encoding* full, const Statement& line) const {
    if (!full->withoutOptional) {
        return full;
    }
    for (const Operand& arg : instructionOf(line)->operands) {
        if (arg.regEntry && *arg.regEntry < machine->registers.size() &&
            machine->registers[*arg.regEntry].required == full->optionalField) {
            return full;
        }
    }
    return optionalByteClear(*full, line) ? full->withoutOptional.get() : full;
}

// Whether every bit of the optional field's byte, but its own, is 0 for
// this line: constants, set values and register numbers only.
bool Encoder::optionalByteClear(const ptasm::Encoding& full, const Statement& line) const {
    const ptasm::FieldPiece& marker = cpu->isa().field(full.optionalField)->pieces.front();
    constexpr int kByteBits = 8;
    int const low = (marker.lsb / kByteBits) * kByteBits;
    for (const std::string& name : full.format.fields) {
        const ptasm::FieldDef& field = *cpu->isa().field(name);
        if (name == full.optionalField) {
            continue;
        }
        std::optional<uint64_t> value;
        if (field.build == ptasm::Build::con) {
            value = field.value;
        } else if (auto const set = full.setValues.find(name); set != full.setValues.end()) {
            value = set->second;
        } else if (field.build == ptasm::Build::reg) {
            if (const Operand* arg = operandPart(line, full.operandFields.at(name))) {
                value = static_cast<uint64_t>(arg->value);
            }
        }
        for (const ptasm::FieldPiece& piece : field.pieces) {
            if (piece.lsb < low || piece.lsb >= low + kByteBits) {
                continue;
            }
            uint64_t const mask = (uint64_t{1} << static_cast<unsigned>(piece.bits)) - 1;
            if (!value || ((*value >> static_cast<unsigned>(piece.valueLsb)) & mask) != 0) {
                return false; // a number there, or a bit set
            }
        }
    }
    return true;
}

std::string Encoder::registerSpace(const Operand& arg) const {
    if (arg.type == ArgType::immediate && arg.regEntry && *arg.regEntry < machine->registers.size()) {
        return machine->registers[*arg.regEntry].space;
    }
    return {};
}

int Encoder::registerBits(const Operand& arg) const {
    if (arg.regEntry && *arg.regEntry < machine->registers.size()) {
        int const bits = machine->registers[*arg.regEntry].bits;
        if (bits != 0) {
            return bits;
        }
    }
    return machine->description.regBits;
}

namespace {


// What a line's register words are, by position: each (number, width),
// in the order the mode's register words come.
using LineRegisters = std::vector<std::vector<std::pair<int, int>>>;

// The checks a form's words need from the line.
struct WordChecks {
    std::function<bool(int)> numberTakes;                  // a sized number (imm8)
    std::function<bool(size_t, const std::string&)> isNamed; // the line's nth register word is that register
    std::function<bool(int64_t)> isValue;                    // the operand is that constant
};

// A sized number word's width, and whether its field reads it signed.
struct NumberWidth {
    int bits{};
    bool isSigned = true;
};

bool fitsWidth(int64_t value, NumberWidth width) {
    constexpr int kWidest = 63;
    if (width.bits > kWidest) {
        return true;
    }
    // A field the CPU sign-extends takes the signed range only (x86's imm8
    // in a 32-bit add: 200 doesn't fit); any other, either reading, as the
    // field rule (§6.3) does (an 8-bit add takes -5 or 251).
    int64_t const span = int64_t{1} << static_cast<unsigned>(width.bits);
    bool const asSigned = value >= -(span / 2) && value < span / 2;
    return width.isSigned ? asSigned : asSigned || (value >= 0 && value < span);
}

// One operand position's sized number word (imm8).
struct SizedNumber {
    size_t position{};
    int bits{};
};

// Whether that word takes `constant`, as the field it fills reads it.
bool numberFits(const ptasm::InstructionSet& isa, const ptasm::Encoding& encoding, SizedNumber number,
                const std::optional<int64_t>& constant) {
    if (!constant) {
        return false;
    }
    for (const auto& [name, where] : encoding.operandFields) {
        if (std::cmp_equal(where.position, number.position) && where.part.starts_with("num")) {
            const ptasm::FieldDef* field = isa.field(name);
            return fitsWidth(*constant, {.bits = number.bits, .isSigned = field != nullptr && field->isSigned});
        }
    }
    return fitsWidth(*constant, {.bits = number.bits, .isSigned = true});
}

bool isNumberWord(ptasm::Word word) {
    return word == ptasm::Word::imm || word == ptasm::Word::local || word == ptasm::Word::reloc;
}

// Where a word is: its index, and how many register words come before it.
struct WordAt {
    size_t word{};
    size_t registerWord{};
};

// A word naming a register or taking one constant: the line's must be it.
// Either counts as a named register does, beating the general forms.
bool fixedMatches(const ptasm::Mode& wanted, WordAt place, FormMatch& match, const WordChecks& checks) {
    size_t const word = place.word;
    size_t const registerWord = place.registerWord;
    if (std::string const named = ptasm::namedOf(wanted, word); !named.empty()) {
        ++match.named;
        if (!checks.isNamed(registerWord, named)) {
            return false;
        }
    }
    if (std::optional<int64_t> const value = ptasm::valueOf(wanted, word)) {
        ++match.named;
        return checks.isValue(*value);
    }
    return true;
}

// One operand's mode against a form's; `match` gathers how.
bool modeMatches(const ptasm::Mode& wanted, const ptasm::Mode& line, FormMatch& match, const WordChecks& checks) {
    if (wanted.depth != line.depth || wanted.part != line.part || wanted.words.size() != line.words.size() ||
        (wanted.width != 0 && wanted.width != line.width)) {
        return false;
    }
    match.specific += wanted.width != 0 ? 1 : 0;
    size_t registerWord = 0;
    for (size_t word = 0; word < wanted.words.size(); ++word) {
        if (wanted.words[word] != line.words[word]) {
            if (wanted.words[word] != ptasm::Word::reloc || line.words[word] != ptasm::Word::local) {
                return false;
            }
            match.fallback = true;
        }
        if (ptasm::spaceOf(wanted, word) != ptasm::spaceOf(line, word)) {
            return false; // a register's name in a space only where a form takes that space (plan 0.2:E1.A5)
        }
        if (!fixedMatches(wanted, {.word = word, .registerWord = registerWord}, match, checks)) {
            return false;
        }
        registerWord += wanted.words[word] == ptasm::Word::reg ? 1 : 0;
        int const bits = ptasm::bitsOf(wanted, word);
        if (bits == 0) {
            continue;
        }
        ++match.specific;
        if (isNumberWord(wanted.words[word]) ? !checks.numberTakes(bits) : bits != ptasm::bitsOf(line, word)) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<std::pair<int, int>> Encoder::namedRegister(const std::string& name) const {
    for (const Register& entry : machine->registers) {
        std::string lowered = entry.name;
        std::ranges::transform(lowered, lowered.begin(), [](unsigned char letter) { return std::tolower(letter); });
        if (lowered == name && entry.number) {
            return std::pair{*entry.number, entry.bits != 0 ? entry.bits : machine->description.regBits};
        }
    }
    if (name.size() > 1 && name.front() == 'r' && name.find_first_not_of("0123456789", 1) == std::string::npos) {
        return std::pair{std::stoi(name.substr(1)), machine->description.regBits};
    }
    return std::nullopt;
}

bool Encoder::candidateMatches(Candidate candidate, const ptasm::Form& form, const Instruction* instruction,
                               const std::vector<std::vector<std::pair<int, int>>>& registers, FormMatch& match,
                               const Reach* reach) const {
    if (candidate.candidate->size() != form.size()) {
        return false;
    }
    for (size_t position = 0; position < form.size(); ++position) {
        WordChecks const checks{
            .numberTakes =
                [&](int bits) {
                    if (instruction == nullptr) {
                        return true;
                    }
                    const std::vector<std::optional<int64_t>>& constants = instruction->constants;
                    std::optional<int64_t> const constant =
                        position < constants.size() ? constants[position] : std::nullopt;
                    if (!constant && reach != nullptr && reach->optimistic) {
                        return true;
                    }
                    return numberFits(cpu->isa(), *candidate.encoding, {.position = position, .bits = bits}, constant);
                },
            .isNamed =
                [&](size_t index, const std::string& name) {
                    if (instruction == nullptr) {
                        return false;
                    }
                    std::optional<std::pair<int, int>> const wanted = namedRegister(name);
                    return wanted && index < registers[position].size() && registers[position][index] == *wanted;
                },
            .isValue =
                [&](int64_t value) {
                    if (instruction == nullptr) {
                        return false;
                    }
                    const std::vector<std::optional<int64_t>>& constants = instruction->constants;
                    return position < constants.size() && constants[position] == value;
                }};
        if (!modeMatches((*candidate.candidate)[position], form[position], match, checks)) {
            return false;
        }
    }
    return true;
}

bool Encoder::reaches(const ptasm::Encoding& encoding, const Reach& reach) const {
    const ptasm::Encoding* actual = actualEncoding(&encoding, *reach.line);
    auto const size = static_cast<int64_t>(actual->bytes.empty() ? static_cast<size_t>(actual->format.size)
                                                                 : actual->bytes.size());
    int64_t const pc = reach.line->address + (machine->description.relOffset == RelOffset::before ? 0 : size);
    return std::ranges::all_of(encoding.operandFields, [&](const auto& entry) {
        const auto& [name, where] = entry;
        const ptasm::FieldDef* field = cpu->isa().field(name);
        if (field == nullptr || field->build != ptasm::Build::pcrel || !where.part.starts_with("num") ||
            std::cmp_greater_equal(where.position, reach.targets.size())) {
            return true;
        }
        const std::optional<int64_t>& target = reach.targets[static_cast<size_t>(where.position)];
        return !target || ptasm::fitsDistance(*field, *target - pc);
    });
}

// With relaxation: whether a candidate is at least `atLeast` bytes for
// the line, and reaches its local targets.
bool Encoder::passesReach(const ptasm::Encoding& encoding, const Reach& reach, size_t atLeast) const {
    const ptasm::Encoding* actual = actualEncoding(&encoding, *reach.line);
    size_t const size = actual->bytes.empty() ? static_cast<size_t>(actual->format.size) : actual->bytes.size();
    return size >= atLeast && reaches(encoding, reach);
}

size_t Encoder::sizeOf(const Statement& line, const ptasm::Form& form) const {
    const ptasm::Encoding* encoding = findEncoding(instructionOf(line)->mnemonic, form);
    if (encoding == nullptr || encoding->error) {
        return 0;
    }
    encoding = actualEncoding(encoding, line);
    return encoding->bytes.empty() ? static_cast<size_t>(encoding->format.size) : encoding->bytes.size();
}

const ptasm::Form* Encoder::matchForm(const std::string& mnemonic, const ptasm::Form& form,
                                      const Instruction* instruction, const Reach* reach, size_t atLeast) const {
    const std::map<ptasm::Form, ptasm::Encoding>* forms = cpu->isa().formsMap(mnemonic);
    if (forms == nullptr) {
        return nullptr;
    }
    LineRegisters registers(form.size());
    if (instruction != nullptr) {
        for (const Operand& arg : instruction->operands) {
            if (arg.type != ArgType::none && arg.operand < form.size() && classifyArgType(arg.type).hasReg) {
                registers[arg.operand].emplace_back(static_cast<int>(arg.value), registerBits(arg));
            }
        }
    }
    const ptasm::Form* best = nullptr;
    std::tuple<bool, int, size_t, int> bestRank;
    for (const auto& [candidate, encoding] : *forms) {
        FormMatch match;
        if (!candidateMatches({.candidate = &candidate, .encoding = &encoding}, form, instruction, registers, match,
                              reach)) {
            continue;
        }
        // An error form has no size; it is taken only when no real one fits.
        size_t size = encoding.bytes.empty() ? static_cast<size_t>(encoding.format.size) : encoding.bytes.size();
        if (encoding.error) {
            size = SIZE_MAX;
        } else if (reach != nullptr && !passesReach(encoding, *reach, atLeast)) {
            continue;
        }
        // A form naming the line's register beats any general one (plan
        // 0.2:E1.A2); then the smallest; then the most widths named.
        std::tuple<bool, int, size_t, int> const rank{match.fallback, -match.named, size, -match.specific};
        if (best == nullptr || rank < bestRank) {
            best = &candidate;
            bestRank = rank;
        }
    }
    return best;
}

ptasm::Form Encoder::chooseForm(const Instruction& instruction, const ptasm::Form& form, const Reach* reach,
                                size_t atLeast) const {
    if (!usesWidths()) {
        return form;
    }
    const ptasm::Form* matched = matchForm(instruction.mnemonic, form, &instruction, reach, atLeast);
    if (matched == nullptr && reach != nullptr) { // nothing reaches: the error comes when encoding
        matched = matchForm(instruction.mnemonic, form, &instruction);
    }
    return matched != nullptr ? *matched : form;
}

void Encoder::reportMissingForm(const Statement& line) const {
    const Instruction& ins = *instructionOf(line);
    if (!cpu->isa().hasMnemonic(ins.mnemonic)) {
        diagnostics->encodingError(line.lineNumber,
                              "'" + ins.mnemonic + "' isn't an instruction of " + displayName(*machine));
        return;
    }
    std::string accepted;
    for (const std::string& form : acceptedForms(cpu->isa().formsOf(ins.mnemonic))) {
        accepted += (accepted.empty() ? "" : "; ") + (form.empty() ? std::string("(no operands)") : form);
    }
    // A memory operand whose width nothing gives, where every memory form names one.
    bool const unsized = usesWidths() && std::ranges::any_of(ins.form, [](const ptasm::Mode& mode) {
        return mode.depth > 0 && mode.width == 0;
    });
    std::string const hint = unsized ? " (the memory operand's width isn't given: an AT&T suffix, or Intel's "
                                       "'dword ptr', says it)"
                                     : "";
    diagnostics->encodingError(line.lineNumber, ins.mnemonic + " has no '" + ptasm::formText(ins.form) + "' form" +
                                                    hint);
    diagnostics->note(ins.mnemonic + " accepts: " + accepted);
}

bool Encoder::computeSize(Statement& line){
		// Data and padding lines carry their own bytes and have no rule.
		if (instructionOf(line) == nullptr) {
			return true;
		}
		const Instruction& ins = *instructionOf(line);
		if(line.size > 0){
			return true;
		}
        const ptasm::Encoding* encoding = findEncoding(ins.mnemonic, ins.form);
        if (encoding == nullptr) {
            if (verbose) {
                std::cout << "# Not Found: " << ins.mnemonic << " " << ptasm::formText(ins.form) << '\n';
            }
            reportMissingForm(line);
            return false;
        }
        if (encoding->error) {
            diagnostics->error(line.lineNumber, ins.mnemonic + ": " + *encoding->error);
            return false;
        }
        encoding = actualEncoding(encoding, line);
        line.size = encoding->bytes.empty() ? static_cast<size_t>(encoding->format.size)
                                                       : encoding->bytes.size();
        line.bytes.assign(line.size, 0);
        if (verbose) {
            std::cout << "# Found: " << ins.mnemonic << " " << ptasm::formText(ins.form) << " Size= " << line.size << '\n';
        }
		return true;
	};

// A sequence's one relocation (plan 0.2:E3.T1), at its first
// instruction: the linker fills the whole sequence, so no field is
// cleared (an empty mask the instruction's size).
void Encoder::recordSequenceRelocation(Statement& line) const {
    if (!line.expansion.has_value()) {
        return;
    }
    const Statement::Expansion& expansion = *line.expansion;
    if (!expansion.target.has_value() || expansion.relocation.empty()) {
        return;
    }
    const Operand& target = *expansion.target;
    std::string const kind = expansion.relocation;
    std::string symbol;
    int64_t addend = target.terms.empty() ? 0 : target.terms.front().value;
    if (target.symbolRef) {
        symbol = target.symbolRef->symbol;
        addend = target.symbolRef->addend;
    }
    std::optional<int> type;
    if (machine->elf) {
        auto const known = machine->elf->relocations.find(kind);
        if (known != machine->elf->relocations.end()) {
            type = known->second;
        }
    }
    line.relocations.push_back(Relocation{.offset = 0,
                                          .type = type,
                                          .kind = kind,
                                          .addend = addend,
                                          .size = static_cast<int>(line.size),
                                          .symbol = symbol,
                                          .fieldMask = std::vector<std::uint8_t>(line.size, 0)});
}

bool Encoder::encode(Statement& line){
        if (instructionOf(line) == nullptr) {
            return true;
        }
        const Instruction& ins = *instructionOf(line);
        const ptasm::Encoding* encoding = findEncoding(ins.mnemonic, ins.form);
        if (encoding == nullptr) {
            if (line.size > 0) { // sized under a form that resolution changed
                reportMissingForm(line);
            }
            return false; // otherwise already reported by computeSize
        }
        if (encoding->error) {
            return false; // reported when it was sized
        }
        encoding = actualEncoding(encoding, line);
        if (!encoding->bytes.empty()) {
            line.bytes.assign(encoding->bytes.begin(), encoding->bytes.end());
            return true;
        }
        if (std::cmp_not_equal(encoding->format.size, line.size)) {
            diagnostics->error(line.lineNumber, "'" + ins.mnemonic + " " + ptasm::formText(ins.form) + "' is " +
                                                    std::to_string(encoding->format.size) +
                                                    " bytes, but its size was chosen before a forward reference was "
                                                    "resolved; define the symbol before this line");
            return false;
        }
        line.bytes.assign(line.size, 0);
        for (const std::string& name : encoding->format.fields) {
            writeField(name, *encoding, line);
        }
        recordSequenceRelocation(line);
        if (bigEndian()) {
            // Fields are placed into the instruction as one little-endian
            // number; big-endian stores that number most significant byte
            // first, as GAS does.
            std::ranges::reverse(line.bytes);
            for (Relocation& reloc : line.relocations) {
                std::ranges::reverse(reloc.fieldMask);
            }
        }
        if (verbose) {
            for(auto byte: line.bytes){
                std::cout << std::bitset<kBitsPerByte>(int(byte) & kByteMask) << " ";
            }
            std::cout << '\n';
        }
        return true;
	};

// A pcrel field's value: a constant [pc + 5] as the displacement it is,
// else the distance from the PC (`where.target`), relocated as it needs.
bool Encoder::pcrelValue(PcrelField site, PcrelTarget where, int64_t& value, Statement& line) {
    const ptasm::FieldDef& field = *site.field;
    if (isDisplacement(*site.arg) || (field.distance && !site.arg->symbolRef && site.arg->part.empty())) {
        if (!ptasm::fitsDistance(field, value)) {
            diagnostics->error(line.lineNumber, "displacement " + std::to_string(value) + " out of range for field '" +
                                                    shownField(*site.name) + "'");
            return false;
        }
        return true;
    }
    int64_t const target = value;
    value -= where.target;
    // An address part's range is storePart's check.
    if (site.arg->part.empty() && !ptasm::fitsDistance(field, value)) {
        diagnostics->error(line.lineNumber, "relative offset " + std::to_string(value) + " out of range for field '" +
                                                shownField(*site.name) + "'");
        return false;
    }
    auto const formTarget = site.encoding->targets.find(*site.name);
    auto const ownPart = field.parts.find(site.arg->part);
    bool const viaGot =
        ownPart != field.parts.end() && ownPart->second.relocation && throughGot(*ownPart->second.relocation);
    recordPcrelRelocation(*site.arg, formTarget != site.encoding->targets.end() ? formTarget->second : field.target,
                          site.layout, {.target = target, .pcFromField = where.pcFromField}, viaGot, line);
    return true;
}

bool Encoder::writeField(const std::string& name, const ptasm::Encoding& encoding, Statement& line) {
        const ptasm::FieldDef& field = *cpu->isa().field(name);
        std::vector<uint8_t> bytes(line.bytes.begin(), line.bytes.end());
        auto const store = [&](uint64_t value) {
            ptasm::placeField(field, value, bytes);
            line.bytes.assign(bytes.begin(), bytes.end());
        };
        if (field.build == ptasm::Build::con) {
            store(field.value);
            return true;
        }
        if (auto const set = encoding.setValues.find(name); set != encoding.setValues.end()) {
            store(set->second);
            return true;
        }
        const Operand* arg = operandPart(line, encoding.operandFields.at(name));
        if (arg == nullptr) {
            diagnostics->encodingError(line.lineNumber, "'" + instructionOf(line)->mnemonic + "': field '" + shownField(name) + "' has no operand to read");
            return false;
        }
        int64_t value = field.build == ptasm::Build::reg ? arg->value : arg->terms[0].value;
        FieldLayout const layout = relocatedLayout(field, line);
        int const fieldStart = fieldStartOffset(layout.opLow, layout.bits, line);
        size_t const relocationsBefore = line.relocations.size();
        // The PC a pcrel distance is measured from, per machine.description.relOffset.
        int64_t const pc = line.address + (machine->description.relOffset == RelOffset::before ? 0
                                                                           : static_cast<int64_t>(line.size));
        if (!zeroAllowed(name, encoding, value, line)) {
            return false;
        }
        if (field.registerClass) {
            return storeClassRegister(field, *arg, line, store);
        }
        switch (field.build) {
            case ptasm::Build::scl:
                if (value < 1 || value > kMaxScale || !std::has_single_bit(static_cast<uint64_t>(value))) {
                    diagnostics->error(line.lineNumber, "scale " + std::to_string(value) +
                                                            " is not a valid SIB scale; must be 1, 2, 4 or 8");
                    return false;
                }
                value = std::countr_zero(static_cast<uint64_t>(value));
                break;
            case ptasm::Build::addr:
                if (!addrValue(field, *arg, layout, value, line)) {
                    return false;
                }
                break;
            case ptasm::Build::pcrel:
                if (!pcrelValue({.name = &name, .field = &field, .encoding = &encoding, .arg = arg, .layout = layout},
                                {.target = pc, .pcFromField = pc - line.address - fieldStart}, value, line)) {
                    return false;
                }
                if (!arg->part.empty()) {
                    highParts[line.address] = HighPart{.part = arg->part, .value = value,
                                                       .relocated = line.relocations.size() > relocationsBefore};
                }
                break;
            default:
                break;
        }
        auto const ownPart = field.parts.find(arg->part);
        markOwnRelocations(field, ownPart != field.parts.end() ? ownPart->second.relocation : field.relocation,
                           relocationsBefore, line);
        for (size_t index = relocationsBefore; index < line.relocations.size(); ++index) {
            Relocation& relocation = line.relocations[index];
            if (relocation.type && throughGot(*relocation.type)) {
                relocation.namesSymbol = true;
            }
        }
        if (!arg->part.empty()) {
            return storePart(field, *arg, value, line, store);
        }
        if (!fitNumber(name, field, value, line)) {
            return false;
        }
        store(static_cast<uint64_t>(value));
        return true;
    }

bool Encoder::fitNumber(const std::string& name, const ptasm::FieldDef& field, int64_t& value,
                        const Statement& line) {
    std::optional<int64_t> const own = field.signedFrom ? ptasm::signExtendedNumber(field, value) : value;
    bool const fits =
        own && (field.isSigned ? ptasm::fitsDistance(field, *own) : ptasm::fitsField(field, *own));
    if (!fits) {
        diagnostics->error(line.lineNumber, std::to_string(value) + " doesn't fit field '" + shownField(name) +
                                                "' of '" + instructionOf(line)->mnemonic + "'");
        return false;
    }
    value = *own;
    return true;
}

bool Encoder::zeroAllowed(const std::string& name, const ptasm::Encoding& encoding, int64_t value,
                          const Statement& line) {
    if (value != 0 || !encoding.nonzero.contains(name)) {
        return true;
    }
    bool const isRegister = cpu->isa().field(name)->build == ptasm::Build::reg;
    diagnostics->error(line.lineNumber, "'" + instructionOf(line)->mnemonic + "': the " +
                                            (isRegister ? "register" : "number") + " in field '" + shownField(name) +
                                            "' must not be 0");
    return false;
}

// A reg field with a register class: the low bits of a register in it.
bool Encoder::storeClassRegister(const ptasm::FieldDef& field, const Operand& arg, const Statement& line,
                                 const std::function<void(uint64_t)>& store) {
    std::optional<uint64_t> const low = ptasm::classValue(field, arg.value);
    if (low) {
        store(*low);
        return true;
    }
    std::string const written = arg.regEntry && *arg.regEntry < machine->registers.size()
                                    ? machine->registers[*arg.regEntry].name
                                    : "R" + std::to_string(arg.value);
    if (field.registerClass) {
        diagnostics->error(line.lineNumber, "'" + instructionOf(line)->mnemonic + "': " + written +
                                                " isn't in register class '" + field.registerClass->name + "' (" +
                                                field.registerClass->members + ")");
    }
    return false;
}

// A field naming its own relocation type relocates the whole instruction,
// as RISC-V and OR1K relocations do; any other is relocated in place.
FieldLayout Encoder::relocatedLayout(const ptasm::FieldDef& field, const Statement& line) {
        if (field.relocation) {
            return {.bits = static_cast<int>(line.size) * kBitsPerByte, .opLow = 0};
        }
        int const bits = field.pieces.size() == 1 ? field.pieces[0].bits : 0;
        return {.bits = bits, .opLow = field.pieces.front().lsb};
    }

void Encoder::markOwnRelocations(const ptasm::FieldDef& field, std::optional<int> type, size_t from,
                                 Statement& line) {
        if (!type) {
            return;
        }
        std::vector<uint8_t> mask(line.size, 0);
        ptasm::placeField(field, ~uint64_t{0}, mask);
        for (size_t index = from; index < line.relocations.size(); ++index) {
            line.relocations[index].type = type;
            if (field.relocation) {
                line.relocations[index].fieldMask.assign(mask.begin(), mask.end());
            }
        }
    }

// An addr field: a paired part's value, else an absolute relocation if a
// linker must finish it.
bool Encoder::addrValue(const ptasm::FieldDef& field, const Operand& arg, FieldLayout layout, int64_t& value,
                        Statement& line) {
        if (auto const paired = field.parts.find(arg.part);
            paired != field.parts.end() && !paired->second.pairedWith.empty()) {
            return pairedValue(paired->second, arg, layout, value, line);
        }
        if (arg.symbolRef) {
            size_t const before = line.relocations.size();
            recordRelocation(arg.symbolRef->symbol, layout, field.isSigned ? "addr:signed" : "addr",
                             arg.symbolRef->addend, line);
            if (line.relocations.size() > before) {
                line.relocations.back().absolute = true;
            }
        }
        return true;
    }

bool Encoder::pairedValue(const ptasm::FieldDef::Part& paired, const Operand& arg, FieldLayout layout,
                          int64_t& value, Statement& line) {
        auto const high = highParts.find(value);
        if (deferUnpaired && arg.symbolRef && high == highParts.end()) {
            deferred = true;
            value = 0;
            return true;
        }
        if (!arg.symbolRef || arg.symbolRef->addend != 0 || high == highParts.end() ||
            std::ranges::find(paired.pairedWith, high->second.part) == paired.pairedWith.end()) {
            std::string takes;
            for (const std::string& with : paired.pairedWith) {
                takes += (takes.empty() ? "" : " or ") + with + "(...)";
            }
            diagnostics->error(line.lineNumber, arg.part + "(...) must name the label of an instruction in its "
                                                           "section that takes " + takes);
            return false;
        }
        if (!high->second.relocated) {
            value = high->second.value;
            return true;
        }
        recordRelocation(arg.symbolRef->symbol, layout, "addr", 0, line);
        line.relocations.back().namesSymbol = true;
        value = 0;
        return true;
    }

// An address part keeps only some of the address's bits, so the check is
// that the whole address fits machine.description.addressBits, not the field.
bool Encoder::storePart(const ptasm::FieldDef& field, const Operand& arg, int64_t value, Statement& line,
                        const std::function<void(uint64_t)>& store) {
        // Every int64_t is a 64-bit address, either reading; below 64 bits,
        // the signed and the unsigned range both count.
        int const addressBits = machine->description.addressBits;
        bool outside = false;
        if (addressBits < kMaxFieldBits - 1) {
            int64_t const low = -(int64_t{1} << static_cast<unsigned>(addressBits - 1));
            int64_t const high = (int64_t{1} << static_cast<unsigned>(addressBits)) - 1;
            outside = value < low || value > high;
        }
        if (outside) {
            diagnostics->error(line.lineNumber, arg.part + "(" + std::to_string(value) + ") isn't a " +
                                                    std::to_string(machine->description.addressBits) + "-bit address");
            return false;
        }
        if (field.round) {
            int lowest = kMaxFieldBits;
            for (const ptasm::FieldPiece& piece : field.pieces) {
                lowest = std::min(lowest, piece.valueLsb);
            }
            value += int64_t{1} << static_cast<unsigned>(lowest - 1);
        }
        store(static_cast<uint64_t>(value));
        return true;
    }

void Encoder::recordPcrelRelocation(const Operand& arg, ptasm::Target target, FieldLayout layout, PcrelTarget where,
                                  bool viaGot, Statement& line) {
        // An ELF PC-relative relocation counts from the field itself; the
        // addend moves that to the CPU's PC.
        if (arg.part.starts_with("@") && arg.symbolRef) {
            // sym@PLT, sym@GOTPCREL: always the linker's, by the part's own
            // type, as GAS and llvm-mc write it (plan 0.2:E2.T1).
            recordRelocation(arg.symbolRef->symbol, layout, "pcrel:" + arg.part, arg.symbolRef->addend - where.pcFromField,
                             line);
        } else if (viaGot && arg.symbolRef) {
            // A GOT entry is the linker's, even for a label here (plan 0.2:E2.A5).
            recordRelocation(arg.symbolRef->symbol, layout, "pcrel", arg.symbolRef->addend - where.pcFromField, line);
        } else if (!arg.symbolRef) {
            // A fixed address: the linker moves this line, so it computes
            // the distance, from no symbol (as GAS does).
            recordRelocation("", layout, "pcrel", where.target - where.pcFromField, line);
        } else if (!arg.symbolRef->local || (arg.symbolRef->global && !resolvesGlobalJump(target))) {
            // A .GLOBAL label may be bound elsewhere at link time, so a
            // reference to it relocates even from its own section, except
            // a jump on a target whose assembler resolves those (x86's GAS).
            std::string kind = "pcrel";
            if (target == ptasm::Target::call) {
                kind = "pcrel:call";
            } else if (target == ptasm::Target::jump) {
                kind = "pcrel:jump";
            }
            recordRelocation(arg.symbolRef->symbol, layout, kind, arg.symbolRef->addend - where.pcFromField, line);
        }
    }

bool Encoder::throughGot(int type) const {
        return machine->elf && machine->elf->gotRelocations.contains(type);
    }

bool Encoder::resolvesGlobalJump(ptasm::Target target) const {
        return target == ptasm::Target::jump && machine->elf && machine->elf->globalJumps == GlobalJumps::resolve;
    }

int Encoder::fieldStartOffset(int lsb, int bits, const Statement& line) const {
        int const lowByte = lsb / kBitsPerByte;
        if (!bigEndian()) {
            return lowByte;
        }
        int const highByte = (lsb + bits + kBitsPerByte - 1) / kBitsPerByte;
        return static_cast<int>(line.size) - highByte;
    }

bool Encoder::encodeData(Statement& line) {
        const Data& slots = *dataOf(line);
        int const bits = slots.slotBytes * kBitsPerByte;
        auto const slot = static_cast<size_t>(slots.slotBytes);
        ptasm::FieldDef slotField;
        slotField.pieces.push_back(ptasm::FieldPiece{.bits = bits, .lsb = 0, .valueLsb = 0});
        bool allFit = true;
        for (size_t i = 0; i < slots.operands.size(); ++i) {
            const Operand& arg = slots.operands[i];
            int64_t const value = arg.terms.front().value;
            bool const outsideAddresses =
                slots.addressSlot && (value < 0 || (machine->description.addressBits < kMaxFieldBits &&
                                                   std::cmp_greater_equal(value, uint64_t{1} << static_cast<unsigned>(
                                                                                     machine->description.addressBits))));
            if (!ptasm::fitsField(slotField, value) || outsideAddresses) {
                std::string const limit = outsideAddresses ? std::to_string(machine->description.addressBits) + "-bit address"
                                                           : std::to_string(slots.slotBytes) + "-byte slot";
                diagnostics->error(line.lineNumber, std::to_string(value) + " doesn't fit a " + limit);
                allFit = false;
                continue;
            }
            for (size_t byte = 0; byte < slot; ++byte) {
                size_t const shift = bigEndian() ? slot - 1 - byte : byte;
                line.bytes[(i * slot) + byte] =
                    static_cast<std::uint8_t>((static_cast<uint64_t>(value) >> (shift * kBitsPerByte)) & kByteMask);
            }
            if (arg.symbolRef && arg.symbolRef->subtracted) {
                // A - B as a pair at the slot: A (and the constants) added, B subtracted.
                for (const auto& [half, symbol, addend] :
                     {std::tuple<std::string, std::string, int64_t>{"add", arg.symbolRef->symbol, arg.symbolRef->addend},
                      {"sub", *arg.symbolRef->subtracted, 0}}) {
                    line.relocations.push_back(Relocation{.offset = i * slot,
                                                          .type = relocationType(bits, half),
                                                          .kind = half + std::to_string(bits),
                                                          .addend = addend,
                                                          .size = slots.slotBytes,
                                                          .symbol = symbol});
                }
            } else if (arg.symbolRef && arg.symbolRef->fromHere) {
                // A - B, B in this section: A's distance from the slot, plus the slot's from B.
                int64_t const slotAddress = line.address + static_cast<int64_t>(i * slot);
                line.relocations.push_back(Relocation{.offset = i * slot,
                                                      .type = relocationType(bits, "pcrel"),
                                                      .kind = "pcrel" + std::to_string(bits),
                                                      .addend = arg.symbolRef->addend + slotAddress,
                                                      .size = slots.slotBytes,
                                                      .symbol = arg.symbolRef->symbol});
            } else if (arg.symbolRef) {
                line.relocations.push_back(Relocation{.offset = i * slot,
                                                      .type = relocationType(bits, "addr"),
                                                      .kind = "addr" + std::to_string(bits),
                                                      .addend = arg.symbolRef->addend,
                                                      .size = slots.slotBytes,
                                                      .symbol = arg.symbolRef->symbol,
                                                      .absolute = true});
            }
        }
        return allFit;
    }

bool Encoder::hasEncoding(const std::string& mnemonic, const ptasm::Form& form) const {
        return findAnyEncoding(mnemonic, form) != nullptr;
    }

bool Encoder::feedsBranch(const std::string& mnemonic, const ptasm::Form& form, size_t position) const {
        const ptasm::Encoding* encoding = findAnyEncoding(mnemonic, form);
        if (encoding == nullptr) {
            return false;
        }
        return std::ranges::any_of(encoding->operandFields, [&](const auto& entry) {
            const ptasm::FieldDef* field = cpu->isa().field(entry.first);
            auto const target = encoding->targets.find(entry.first);
            return std::cmp_equal(entry.second.position, position) && field != nullptr &&
                   field->build == ptasm::Build::pcrel && target != encoding->targets.end() &&
                   target->second != ptasm::Target::data;
        });
    }

std::optional<int> Encoder::relocationType(int bits, const std::string& kind) const {
        // "pcrel:call" tries "pcrel32:call", "pcrel:call", then the plain
        // pcrel keys (likewise ":jump"); others try "<kind><bits>", then
        // "<kind>". "addr:signed" has no fallback: a zero-extending type
        // would let the linker accept an address the CPU then misreads.
        size_t const colon = kind.find(':');
        std::string const base = kind.substr(0, colon);
        std::string const suffix = colon == std::string::npos ? "" : kind.substr(colon);
        std::string const sized = base + std::to_string(bits);
        std::vector<std::string> keys = {sized + suffix, base + suffix};
        // A part written after the symbol (":@plt") names its own type: no fallback.
        if (!suffix.empty() && suffix != ":signed" && !suffix.starts_with(":@")) {
            keys.push_back(sized);
            keys.push_back(base);
        }
        for (const std::string& key : keys) {
            if (!machine->elf) {
                break;
            }
            auto const typeIt = machine->elf->relocations.find(key);
            if (typeIt != machine->elf->relocations.end()) {
                return typeIt->second;
            }
        }
        return std::nullopt;
    }

void Encoder::recordRelocation(const std::string& relocSymbol, FieldLayout layout, const std::string& kind,
                              int64_t addend, Statement& line) {
        bool const aligned = layout.bits != 0 && layout.opLow % kBitsPerByte == 0 && layout.bits % kBitsPerByte == 0;
        size_t const colon = kind.find(':');
        std::string const sizedKind = kind.substr(0, colon) + std::to_string(layout.bits) +
                                      (colon == std::string::npos ? "" : kind.substr(colon));
        line.relocations.push_back(Relocation{
            .offset = aligned ? static_cast<size_t>(fieldStartOffset(layout.opLow, layout.bits, line)) : 0,
            .type = relocationType(layout.bits, kind),
            .kind = sizedKind,
            .addend = addend,
            .size = layout.bits / kBitsPerByte,
            .symbol = relocSymbol,
            .aligned = aligned,
        });
    };

namespace {

bool isMemory(const Operand& arg) {
    return arg.type == ArgType::registerIndirect || arg.type == ArgType::indexed;
}

int64_t sumOf(const std::vector<ptasm::Pseudo::StepTerm>& terms) {
    int64_t sum = 0;
    for (const auto& term : terms) {
        sum += term.negated ? -term.value : term.value;
    }
    return sum;
}

} // namespace

bool Encoder::hasTarget(const std::string& mnemonic) const {
    const std::map<ptasm::Form, ptasm::Encoding>* forms = cpu->isa().formsMap(mnemonic);
    return forms != nullptr && std::ranges::any_of(*forms, [&](const auto& form) {
               return std::ranges::any_of(form.second.operandFields, [&](const auto& entry) {
                   const ptasm::FieldDef* field = cpu->isa().field(entry.first);
                   return field != nullptr && field->build == ptasm::Build::pcrel;
               });
           });
}

bool Encoder::fitsTargets(const Statement& line, const ptasm::Form& form,
                          const std::vector<std::optional<int64_t>>& targets) const {
    const std::string& mnemonic = instructionOf(line)->mnemonic;
    const ptasm::Form* matched = matchForm(mnemonic, form, instructionOf(line));
    const ptasm::Encoding* encoding = findEncoding(mnemonic, matched != nullptr ? *matched : form);
    if (encoding == nullptr) {
        return false;
    }
    // Only a bare label of this section: a number, `label+2` or another
    // section's takes the 32-bit form, as llvm-mc (but it compresses a number).
    for (const auto& [name, where] : encoding->operandFields) {
        const ptasm::FieldDef* field = cpu->isa().field(name);
        if (field == nullptr || field->build != ptasm::Build::pcrel) {
            continue;
        }
        for (const Operand& arg : instructionOf(line)->operands) {
            if (!std::cmp_equal(arg.operand, where.position)) {
                continue;
            }
            bool const bare = arg.terms.size() == 1 && !arg.terms.front().label.empty();
            if (!bare || arg.operand >= targets.size() || !targets[arg.operand]) {
                return false;
            }
        }
    }
    return reaches(*encoding, {.line = &line, .targets = targets});
}

namespace {

// What each operand of a compressed form is bound to, and how many the
// "same" entry and the form fix.
struct Binding {
    std::vector<std::optional<Operand>> bound;
    std::vector<std::optional<int64_t>> numbers;
    size_t fixed = 0;
};

bool bindOperand(Binding& binding,
                 size_t index,
                 const Operand& arg,
                 std::optional<int64_t> number) {
    if (index >= binding.bound.size()) {
        return false;
    }
    std::optional<Operand>& held = binding.bound[index];
    if (!held) {
        held.emplace(arg).operand = index;
        binding.numbers[index] = number;
        return true;
    }
    if (held->type == ArgType::reg) {
        return arg.type == ArgType::reg && arg.value == held->value;
    }
    return number && binding.numbers[index] == number;
}

// The line's operand at each of the entry's positions; false if they don't pair up.
bool placeOperands(const Instruction& instruction,
                   const std::vector<std::optional<int64_t>>& constants,
                   const ptasm::Compression& entry,
                   bool swapped,
                   std::vector<const Operand*>& line,
                   std::vector<std::optional<int64_t>>& values) {
    for (const Operand& arg : instruction.operands) {
        if (arg.type == ArgType::none) {
            continue;
        }
        size_t position = arg.operand;
        if (swapped && entry.swap) {
            auto const [first, second] = *entry.swap;
            if (position == first) {
                position = second;
            } else if (position == second) {
                position = first;
            }
        }
        if (position >= line.size() || line[position] != nullptr) {
            return false;
        }
        line[position] = &arg;
        values[position] = arg.operand < constants.size() ? constants[arg.operand] : std::nullopt;
    }
    return true;
}

// One operand of a "same" entry against the line's.
bool matchStep(const ptasm::Pseudo::StepOperand& want,
               const Operand& operand,
               std::optional<int64_t> value,
               Binding& binding) {
    const Operand* arg = &operand;
    bool matches = true;
    if (want.whole) {
        matches = bindOperand(binding, *want.whole, *arg, value);
    } else if (want.depth > 0) {
        matches = isMemory(*arg) && want.reg && arg->value == *want.reg &&
                  (arg->type == ArgType::registerIndirect || value == sumOf(want.terms));
        if (!want.reg && want.regOperand && isMemory(*arg) &&
            (arg->type == ArgType::registerIndirect || value == sumOf(want.terms))) {
            Operand base = *arg;
            base.type = ArgType::reg;
            base.terms.clear();
            matches = bindOperand(binding, *want.regOperand, base, std::nullopt);
        }
    } else if (want.regOperand) {
        matches =
            arg->type == ArgType::reg && bindOperand(binding, *want.regOperand, *arg, std::nullopt);
    } else if (want.reg) {
        matches = arg->type == ArgType::reg && arg->value == *want.reg;
        ++binding.fixed;
    } else if (want.terms.size() == 1 && want.terms.front().operand) {
        matches = bindOperand(binding, *want.terms.front().operand, *arg, value);
    } else {
        matches = arg->type == ArgType::immediate && value == sumOf(want.terms);
        ++binding.fixed;
    }
    return matches;
}

// Whether each operand of the form takes what is bound to it.
using Lookup = std::function<std::optional<std::pair<int, int>>(const std::string&)>;
bool formTakes(const ptasm::Form& form, Binding& binding, const Lookup& namedRegister) {
    bool matches = true;
    for (size_t index = 0; matches && index < form.size(); ++index) {
        if (!binding.bound[index]) {
            return false;
        }
        const ptasm::Mode& mode = form[index];
        const std::optional<Operand>& held = binding.bound[index];
        if (!held) {
            return false;
        }
        const Operand& arg = *held;
        if (std::string const named = ptasm::namedOf(mode, 0); !named.empty() && mode.depth == 0) {
            std::optional<std::pair<int, int>> const wanted = namedRegister(named);
            matches = arg.type == ArgType::reg && wanted && arg.value == wanted->first;
            ++binding.fixed;
        } else if (mode.depth > 0) {
            std::string const base = ptasm::namedOf(mode, 0);
            matches =
                isMemory(arg) && binding.numbers[index].has_value() &&
                (base.empty() || arg.value == namedRegister(base).value_or(std::pair{-1, 0}).first);
            binding.fixed += base.empty() ? 0 : 1;
            if (arg.type == ArgType::registerIndirect) {
                matches = false; // written with its 0 displacement below
            }
        } else if (mode.words.size() == 1 && mode.words.front() == ptasm::Word::reg) {
            matches = arg.type == ArgType::reg;
        }
    }
    return matches;
}

// Every field takes its register or number, and no HINT is made.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one loop, one check per kind of field
bool fieldsTake(const ptasm::InstructionSet& isa,
                const ptasm::Encoding& encoding,
                const Binding& binding) {
    bool matches = true;
    for (const auto& [name, where] : encoding.operandFields) {
        const ptasm::FieldDef* field = isa.field(name);
        auto const index = static_cast<size_t>(where.position);
        if (field == nullptr || index >= binding.bound.size()) {
            return false;
        }
        const std::optional<Operand>& held = binding.bound[index];
        if (!held) {
            return false;
        }
        const Operand& arg = *held;
        bool const forbidsZero = encoding.nonzero.contains(name) || encoding.hint.contains(name);
        if (field->build == ptasm::Build::pcrel) {
            continue; // the layout's
        }
        if (where.part.starts_with("reg")) {
            bool const inClass =
                !field->registerClass || ptasm::classValue(*field, arg.value).has_value();
            matches = inClass && (!forbidsZero || arg.value != 0);
        } else {
            std::optional<int64_t> const value = binding.numbers[index];
            // Known now: a number, or an earlier .equ; a label's address isn't.
            bool const plain = value.has_value();
            std::optional<int64_t> const own =
                plain && field->signedFrom ? ptasm::signExtendedNumber(*field, *value) : value;
            matches = plain && own &&
                      (field->isSigned ? ptasm::fitsDistance(*field, *own) :
                                         ptasm::fitsField(*field, *own)) &&
                      (!forbidsZero || *own != 0);
        }
        if (!matches) {
            break;
        }
    }
    return matches;
}

} // namespace

std::optional<std::pair<Instruction, size_t>> Encoder::compressed(
    const Instruction& instruction,
    const std::vector<std::optional<int64_t>>& constants,
    const ptasm::Compression& entry,
    bool swapped) const {
    const std::map<ptasm::Form, ptasm::Encoding>* forms = cpu->isa().formsMap(entry.mnemonic);
    if (forms == nullptr) {
        return std::nullopt;
    }
    size_t const count = entry.same.operands.size();
    std::vector<const Operand*> line(count, nullptr);
    std::vector<std::optional<int64_t>> values(count);
    if (!placeOperands(instruction, constants, entry, swapped, line, values)) {
        return std::nullopt;
    }
    for (const auto& [form, encoding] : *forms) {
        Binding binding{.bound = std::vector<std::optional<Operand>>(form.size()),
                        .numbers = std::vector<std::optional<int64_t>>(form.size())};
        bool matches = true;
        for (size_t position = 0; matches && position < count; ++position) {
            matches =
                line[position] != nullptr && matchStep(entry.same.operands[position],
                                                       *line[position], values[position], binding);
        }
        if (!matches ||
            !formTakes(form, binding,
                       [this](const std::string& name) { return namedRegister(name); }) ||
            !fieldsTake(cpu->isa(), encoding, binding)) {
            continue;
        }
        Instruction result{.mnemonic = entry.mnemonic, .form = {}, .operands = {}};
        for (const std::optional<Operand>& arg : binding.bound) {
            result.operands.push_back(arg.value_or(Operand{}));
        }
        return std::pair{std::move(result), binding.fixed};
    }
    return std::nullopt;
}
