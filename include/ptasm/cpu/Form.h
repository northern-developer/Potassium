#pragma once
#include <compare>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ptasm {

/// The words an operand mode is built from. `imm`, `local` and `reloc`
/// are a number's class: a constant, an address in the line's own section,
/// one elsewhere. `scale` is AT&T's "* imm" after an index register.
enum class Word : std::uint8_t { reg, imm, local, reloc, pc, scale };

/// One operand's mode: its words inside `depth` brackets -- 0 a value
/// ("reg", "imm"), 1 memory ("[reg + imm]"), 2 memory indirect
/// ("[[pc + local]]").
struct Mode {
    int depth = 0; ///< its brackets: 0 a value, 1 memory, 2 memory indirect
    std::vector<Word> words; ///< its words, in order

    /// The address part its number is ("%hi" in "%hi(local)"); empty for a
    /// whole number.
    std::string part;
    /// Each word's width (plan 0.2:E1.T2): `reg32`, `imm8`; 0 for any.
    /// Empty when no word has one, so a form without widths compares as
    /// before.
    std::vector<int> bits;
    /// A memory operand's width, after its brackets: `[reg + imm]:32`; 0 for any.
    int width = 0;
    /// A register word that names one register (plan 0.2:E1.A2): "rsp" in
    /// `[rsp + imm8]`, lower case; "" for any. Empty when none does.
    std::vector<std::string> named;
    /// A number word that takes one constant only (plan 0.2:E1.T2):
    /// `imm=1`. Empty when none does.
    std::vector<std::optional<int64_t>> values;
    /// A number word written as the name of a register in a space (plan
    /// 0.2:E1.A5): "spr" in `imm|spr`, its number the register's index;
    /// "" for any other. Empty when none is.
    std::vector<std::string> spaces;
    /// Modes order and compare by every member, so forms can key maps.
    friend auto operator<=>(const Mode&, const Mode&) = default;
};

/// A word's width, 0 for any.
inline int bitsOf(const Mode& mode, size_t word) { return word < mode.bits.size() ? mode.bits[word] : 0; }
/// The constant a number word takes, if only one.
inline std::optional<int64_t> valueOf(const Mode& mode, size_t word) {
    return word < mode.values.size() ? mode.values[word] : std::nullopt;
}
/// The register a word names, "" for any.
inline std::string namedOf(const Mode& mode, size_t word) {
    return word < mode.named.size() ? mode.named[word] : std::string();
}

/// The space a number word's register is in, "" for none.
inline std::string spaceOf(const Mode& mode, size_t word) {
    return word < mode.spaces.size() ? mode.spaces[word] : std::string();
}

/// One mode per operand, in Intel order: what an instruction's encoding
/// is looked up by. Empty for no operands.
using Form = std::vector<Mode>;

/// A form as a machine file writes it, one alternative ("reg, [pc + local]",
/// "reg, [reg + %lo(local)]");
/// nothing if it isn't one.
/// `spaces`: the register spaces' names (plan 0.2:E1.A5), each a word.
std::optional<Form> parseForm(std::string_view text, const std::set<std::string>& spaces = {});
/// The text a machine file would write, for messages: "reg, [pc + local]".
std::string formText(const Form& form);
/// The text a machine file would write for one operand's mode: "[reg + imm]".
std::string modeText(const Mode& mode);

/// Every `from` word in the form becomes `to` (the "local" -> "reloc"
/// fallback).
Form replaceWord(Form form, Word from, Word to);

/// "reg32" -> "reg", "imm8" -> "imm": a pattern word without its width.
std::string withoutWidth(const std::string& word);
/// The width a pattern word carries: 32 for "reg32", 0 for "reg".
int widthOf(const std::string& word);

} // namespace ptasm
