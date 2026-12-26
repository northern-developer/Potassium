#include "Problem.h"
#include "DecodeTree.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"

namespace ptsim {
namespace {

constexpr char kUnclaimed = '?';
constexpr char kFieldBit = '.';
constexpr int kBitsPerByte = 8;

// One instruction form as decodetree sees it: per bit, from bit 0, a fixed
// 0 or 1, '-' for a bit that doesn't matter or '.' for an operand field's;
// the segment each bit belongs to (a field piece or a reserved range), so
// the pattern is written in the manual's runs; its operand fields.
struct Pattern {
    std::string bits;
    std::vector<int> segment;
    std::set<std::string> fields;
    std::set<std::string> nonzero; ///< operand fields whose 0 is reserved
};

// A field is written in the pattern itself (`rD:5`) when it is one piece
// whose value starts at bit 0; otherwise it is a `%field` of its own.
bool isInline(const ptasm::FieldDef& field) {
    return field.pieces.size() == 1 && field.pieces.front().valueLsb == 0 && !field.registerClass;
}

// The bits a pattern fixes, and their values.
std::pair<uint32_t, uint32_t> fixedBits(const Pattern& pattern) {
    uint32_t mask = 0;
    uint32_t value = 0;
    for (size_t bit = 0; bit < pattern.bits.size() && bit < std::numeric_limits<uint32_t>::digits; ++bit) {
        if (pattern.bits[bit] == '0' || pattern.bits[bit] == '1') {
            mask |= 1U << bit;
            value |= (pattern.bits[bit] == '1' ? 1U : 0U) << bit;
        }
    }
    return {mask, value};
}

bool isSigned(const ptasm::FieldDef& field) { return field.isSigned || field.build == ptasm::Build::pcrel; }

std::string patternName(const std::string& mnemonic) {
    std::string name;
    for (char const letter : mnemonic) {
        auto const byte = static_cast<unsigned char>(letter);
        name += std::isalnum(byte) != 0 ? static_cast<char>(std::tolower(byte)) : '_';
    }
    return name;
}

// Whether every instruction `wide` matches, `narrow` matches too: each bit
// `wide` fixes, `narrow` fixes the same way.
bool covers(const Pattern& wide, const Pattern& narrow) {
    if (wide.bits.size() != narrow.bits.size()) {
        return false;
    }
    for (size_t bit = 0; bit < wide.bits.size(); ++bit) {
        char const fixed = wide.bits[bit];
        if ((fixed == '0' || fixed == '1') && narrow.bits[bit] != fixed) {
            return false;
        }
    }
    return true;
}

// `wide` takes `narrow`'s place: a reserved 0 stays one only if `narrow`
// reserves it too (C.NOP's immediate is 0, which C.NOP's other form refuses).
void absorb(Pattern& wide, const Pattern& narrow) {
    std::erase_if(wide.nonzero, [&](const std::string& field) { return !narrow.nonzero.contains(field); });
}

// What a bit of a pattern is: its character, and the run it belongs to.
struct Mark {
    char value;
    int segment;
};

// Writes each form's pattern and each line of the file; collects the
// reasons a form can't be decoded.
class Writer {
public:
    Writer(const ptasm::InstructionSet& isa, Problems& problems) : isa(&isa), problems(&problems) {}

    std::optional<Pattern> pattern(const std::string& where, const ptasm::Encoding& encoding);
    std::string fieldDefinition(const std::string& name);
    [[nodiscard]] std::string line(const std::string& name, const Pattern& pattern) const;

private:
    bool fits(const std::string& where, const ptasm::Encoding& encoding);
    void claim(Pattern& pattern, int bit, Mark mark, const std::string& where);
    void claimRanges(Pattern& pattern, const std::vector<std::pair<int, int>>& ranges, char value, int& segment,
                     const std::string& where);
    void claimField(Pattern& pattern, const std::string& name, const ptasm::Encoding& encoding, int& segment,
                    const std::string& where);
    [[nodiscard]] bool writeInline(std::ostringstream& text, const Pattern& pattern, int& bit) const;
    void problem(const std::string& where, const std::string& what) { problems->emplace_back(where + ": " + what); }

    const ptasm::InstructionSet* isa;
    Problems* problems;
    int bits = 0; ///< the width of the form in hand
};

// Whether the form can be one decodetree pattern: fields, not bytes; no
// optional byte.
bool Writer::fits(const std::string& where, const ptasm::Encoding& encoding) {
    if (!encoding.bytes.empty()) {
        problem(where, "written as bytes, so its reserved bits aren't known; write it with fields");
        return false;
    }
    if (!encoding.optionalField.empty()) {
        problem(where, "an optional byte makes its length vary; decodetree's are fixed");
        return false;
    }
    bits = encoding.format.size * kBitsPerByte;
    return true;
}

void Writer::claim(Pattern& pattern, int bit, Mark mark, const std::string& where) {
    if (bit < 0 || bit >= bits) {
        problem(where, "bit " + std::to_string(bit) + " is outside the instruction");
        return;
    }
    pattern.bits[static_cast<size_t>(bit)] = mark.value;
    pattern.segment[static_cast<size_t>(bit)] = mark.segment;
}

void Writer::claimRanges(Pattern& pattern, const std::vector<std::pair<int, int>>& ranges, char value, int& segment,
                         const std::string& where) {
    for (const auto& [low, high] : ranges) {
        for (int bit = low; bit <= high; ++bit) {
            claim(pattern, bit, {.value = value, .segment = segment}, where);
        }
        ++segment;
    }
}

// A field's bits: its constant's or `set` value's, or an operand's.
void Writer::claimField(Pattern& pattern, const std::string& name, const ptasm::Encoding& encoding, int& segment,
                        const std::string& where) {
    const ptasm::FieldDef* field = isa->field(name);
    if (field == nullptr) {
        return;
    }
    std::optional<uint64_t> fixed;
    if (field->build == ptasm::Build::con) {
        fixed = field->value;
    } else if (auto const set = encoding.setValues.find(name); set != encoding.setValues.end()) {
        fixed = set->second;
    } else if (encoding.operandFields.contains(name)) {
        pattern.fields.insert(name);
    } else {
        problem(where, "field '" + name + "' is filled by nothing");
        return;
    }
    for (const ptasm::FieldPiece& piece : field->pieces) {
        for (int bit = 0; bit < piece.bits; ++bit) {
            char value = kFieldBit;
            if (fixed) {
                value = ((*fixed >> static_cast<unsigned>(piece.valueLsb + bit)) & 1U) != 0 ? '1' : '0';
            }
            claim(pattern, piece.lsb + bit, {.value = value, .segment = segment}, where);
        }
        ++segment;
    }
}

std::optional<Pattern> Writer::pattern(const std::string& where, const ptasm::Encoding& encoding) {
    if (!fits(where, encoding)) {
        return std::nullopt;
    }
    Pattern pattern{.bits = std::string(static_cast<size_t>(bits), kUnclaimed),
                    .segment = std::vector<int>(static_cast<size_t>(bits), -1),
                    .fields = {},
                    .nonzero = {}};
    int segment = 0;
    claimRanges(pattern, encoding.format.zeros, '0', segment, where);
    claimRanges(pattern, encoding.format.ignored, '-', segment, where);
    for (const std::string& name : encoding.format.fields) {
        claimField(pattern, name, encoding, segment, where);
    }
    if (pattern.bits.find(kUnclaimed) != std::string::npos) {
        problem(where, "a bit belongs to no field or reserved range");
        return std::nullopt;
    }
    for (const std::string& name : encoding.nonzero) {
        if (pattern.fields.contains(name)) {
            pattern.nonzero.insert(name);
        }
    }
    return pattern;
}

// `%name  lsb:len ...`, most significant piece first; a value whose lowest
// bit isn't bit 0 is shifted back by a function the translator gives.
std::string Writer::fieldDefinition(const std::string& name) {
    const ptasm::FieldDef* field = isa->field(name);
    std::vector<ptasm::FieldPiece> pieces = field->pieces;
    std::ranges::sort(pieces, [](const ptasm::FieldPiece& left, const ptasm::FieldPiece& right) {
        return left.valueLsb > right.valueLsb;
    });
    std::ostringstream text;
    text << '%' << name;
    for (size_t index = 0; index < pieces.size(); ++index) {
        const ptasm::FieldPiece& piece = pieces[index];
        if (index + 1 < pieces.size() && pieces[index + 1].valueLsb + pieces[index + 1].bits != piece.valueLsb) {
            problem("field '" + name + "'", "its pieces leave a gap in its value, which decodetree can't");
        }
        text << ' ' << piece.lsb << ':' << (index == 0 && isSigned(*field) ? "s" : "") << piece.bits;
    }
    if (int const shift = pieces.back().valueLsb; shift != 0) {
        text << " !function=ex_shift_" << shift;
    }
    return text.str();
}

// An inline field whose highest bit is `bit`: written as `name:len`, and
// `bit` moved past it.
bool Writer::writeInline(std::ostringstream& text, const Pattern& pattern, int& bit) const {
    if (pattern.bits[static_cast<size_t>(bit)] != kFieldBit) {
        return false;
    }
    for (const std::string& field : pattern.fields) {
        const ptasm::FieldDef* definition = isa->field(field);
        const ptasm::FieldPiece& top = definition->pieces.back();
        if (isInline(*definition) && top.lsb + top.bits - 1 == bit) {
            text << field << ':' << (isSigned(*definition) ? "s" : "") << top.bits;
            bit -= top.bits;
            return true;
        }
    }
    return false;
}

// The pattern's line: its name, its bits from the highest, in the layout's
// runs, then the fields defined apart.
std::string Writer::line(const std::string& name, const Pattern& pattern) const {
    std::ostringstream text;
    text << name;
    int bit = static_cast<int>(pattern.bits.size()) - 1;
    while (bit >= 0) {
        text << ' ';
        if (writeInline(text, pattern, bit)) {
            continue;
        }
        int const segment = pattern.segment[static_cast<size_t>(bit)];
        while (bit >= 0 && pattern.segment[static_cast<size_t>(bit)] == segment) {
            text << pattern.bits[static_cast<size_t>(bit)];
            --bit;
        }
    }
    for (const std::string& field : pattern.fields) {
        if (!isInline(*isa->field(field))) {
            text << " %" << field;
        }
    }
    return text.str();
}

// An instruction's candidate patterns: of its forms' patterns, those no
// other of its forms covers, each with the form it is written from.
std::vector<std::pair<Pattern, const ptasm::Form*>> candidatePatterns(
    Writer& writer, const std::string& mnemonic, const std::map<ptasm::Form, ptasm::Encoding>& forms) {
    std::vector<std::pair<Pattern, const ptasm::Form*>> kept;
    for (const auto& [form, encoding] : forms) {
        if (encoding.error) {
            continue;
        }
        std::optional<Pattern> found =
            writer.pattern("instruction '" + mnemonic + "' form '" + ptasm::formText(form) + "'", encoding);
        if (!found) {
            continue;
        }
        auto const wider =
            std::ranges::find_if(kept, [&](const auto& other) { return covers(other.first, *found); });
        if (wider != kept.end()) {
            absorb(wider->first, *found);
            continue;
        }
        std::erase_if(kept, [&](const auto& other) {
            bool const covered = covers(*found, other.first);
            if (covered) {
                absorb(*found, other.first);
            }
            return covered;
        });
        kept.emplace_back(*found, &form);
    }
    return kept;
}

// Each instruction's pattern, by its name, with the form it came from.
struct Kept {
    std::string name;
    std::string mnemonic;
    const ptasm::Form* form;
    Pattern pattern;
};

// Each instruction's one pattern. A form whose pattern is exactly another
// instruction's only one is that instruction's other spelling (RISC-V's
// `csrrw rd, csr, imm`, which is CSRRWI), left to it; an instruction left
// with more than one pattern can't be decoded, and is reported.
std::vector<Kept> keptPatterns(const ptasm::InstructionSet& isa, Writer& writer, Problems& problems) {
    std::vector<std::pair<std::string, std::vector<std::pair<Pattern, const ptasm::Form*>>>> candidates;
    std::map<std::string, std::string> only; // a pattern's bits -> the instruction it is the only one of
    for (const std::string& mnemonic : isa.mnemonics()) {
        const std::map<ptasm::Form, ptasm::Encoding>* forms = isa.formsMap(mnemonic);
        if (forms == nullptr) {
            continue;
        }
        candidates.emplace_back(mnemonic, candidatePatterns(writer, mnemonic, *forms));
        if (candidates.back().second.size() == 1) {
            only.emplace(candidates.back().second.front().first.bits, mnemonic);
        }
    }
    std::vector<Kept> patterns;
    for (auto& [mnemonic, kept] : candidates) {
        if (kept.size() > 1) {
            std::erase_if(kept, [&, &name = mnemonic](const auto& candidate) {
                auto const owner = only.find(candidate.first.bits);
                return owner != only.end() && owner->second != name;
            });
        }
        if (kept.size() > 1) {
            problems.emplace_back("instruction '" + mnemonic +
                               "': its forms decode differently, and a decoder needs one pattern per instruction");
            continue;
        }
        if (!kept.empty()) {
            patterns.push_back({.name = patternName(mnemonic), .mnemonic = mnemonic, .form = kept.front().second,
                                .pattern = std::move(kept.front().first)});
        }
    }
    return patterns;
}

// Each pattern's group: those of which one covers another share a number.
std::vector<size_t> groups(const std::vector<const Kept*>& patterns) {
    std::vector<size_t> group(patterns.size());
    for (size_t index = 0; index < group.size(); ++index) {
        group[index] = index;
    }
    for (size_t one = 0; one < patterns.size(); ++one) {
        for (size_t two = 0; two < one; ++two) {
            const Pattern& left = patterns[one]->pattern;
            const Pattern& right = patterns[two]->pattern;
            if (fixedBits(left) != fixedBits(right) && (covers(left, right) || covers(right, left))) {
                size_t const from = group[one];
                size_t const into = group[two];
                std::ranges::replace(group, from, into);
            }
        }
    }
    return group;
}

// One width's file. Patterns one of which covers another are a group, the
// more specific first: its trans_ refuses a reserved word, and decodetree
// then tries the next.
std::string decodeFile(const ptasm::InstructionSet& isa, Writer& writer, const std::vector<const Kept*>& patterns,
                       int width, const std::string& source) {
    std::set<std::string> separate;
    for (const Kept* kept : patterns) {
        for (const std::string& field : kept->pattern.fields) {
            if (!isInline(*isa.field(field))) {
                separate.insert(field);
            }
        }
    }
    std::ostringstream text;
    text << "# The decoder for " << source << ", for QEMU's decodetree, written by ptsim; don't edit it.\n"
         << "# SPDX-License-Identifier: MIT\n"
         << "# The machine file it was written from keeps its own licence.\n"
         << "#\n"
         << "# " << width << "-bit instructions.\n";
    if (!separate.empty()) {
        text << '\n';
        for (const std::string& field : separate) {
            text << writer.fieldDefinition(field) << '\n';
        }
    }
    text << '\n';
    std::vector<size_t> const group = groups(patterns);
    std::set<size_t> written;
    for (size_t index = 0; index < patterns.size(); ++index) {
        if (!written.insert(group[index]).second) {
            continue;
        }
        std::vector<const Kept*> members;
        for (size_t member = index; member < patterns.size(); ++member) {
            if (group[member] == group[index]) {
                members.push_back(patterns[member]);
            }
        }
        if (members.size() == 1) {
            text << writer.line(members.front()->name, members.front()->pattern) << '\n';
            continue;
        }
        std::ranges::stable_sort(members, std::ranges::greater{}, [](const Kept* kept) {
            return std::popcount(fixedBits(kept->pattern).first);
        });
        text << "{\n";
        for (const Kept* kept : members) {
            text << "  " << writer.line(kept->name, kept->pattern) << '\n';
        }
        text << "}\n";
    }
    return text.str();
}

} // namespace

std::map<std::string, std::string> decodeTrees(const LoadedCpu& cpu, const std::string& source, Problems& problems) {
    const ptasm::InstructionSet& isa = cpu.cpu.isa();
    Writer writer(isa, problems);
    std::vector<Kept> const patterns = keptPatterns(isa, writer, problems);
    std::map<int, std::vector<const Kept*>> widths;
    for (const Kept& kept : patterns) {
        widths[static_cast<int>(kept.pattern.bits.size())].push_back(&kept);
    }
    std::map<std::string, std::string> files;
    for (const auto& [width, members] : widths) {
        std::string const name =
            width == widths.rbegin()->first ? "insns.decode" : "insns" + std::to_string(width) + ".decode";
        files[name] = decodeFile(isa, writer, members, width, source);
    }
    return files;
}

std::vector<DecodedInstruction> decodedInstructions(const LoadedCpu& cpu, Problems& problems) {
    const ptasm::InstructionSet& isa = cpu.cpu.isa();
    Writer writer(isa, problems);
    std::vector<DecodedInstruction> decoded;
    for (const Kept& kept : keptPatterns(isa, writer, problems)) {
        auto const [mask, value] = fixedBits(kept.pattern);
        decoded.push_back({.pattern = kept.name, .mnemonic = kept.mnemonic, .form = *kept.form,
                           .encoding = &isa.formsMap(kept.mnemonic)->at(*kept.form),
                           .width = static_cast<int>(kept.pattern.bits.size()), .nonzero = kept.pattern.nonzero,
                           .fixedMask = mask, .fixedValue = value});
    }
    return decoded;
}

} // namespace ptsim
