#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ptasm {

/// The small languages inside a machine file's strings, read with
/// src/grammar/ptasmMachine.g4 (plan 0.2:E5.T3).
enum class MachineLanguage : std::uint8_t { operandPattern, semantics, condition, expansion };

/// One word of an operand pattern: its alternatives ("imm|local|reloc",
/// or one name), the address part wrapping it ("%hi" in "%hi(local)"),
/// and whether it follows a "*" (a scale). Where a word's choices mix
/// names and parts (plan 0.2:E2.A5: "imm|local|reloc|@plt(local|reloc)"),
/// the first group is these and each further one is in `more`, in order.
struct PatternChoice {
	std::vector<std::string> names; ///< the alternatives' names
	std::string part; ///< the address part wrapping them; empty for none
};
/// One word of an operand pattern; see PatternChoice for its parts.
struct PatternWord {
	std::vector<std::string> names; ///< its alternatives ("imm|local|reloc"), or one name
	std::string part; ///< the address part wrapping it ("%hi"); empty for none
	bool scale = false; ///< it follows a "*": a scale
	std::vector<PatternChoice> more; ///< further groups of choices with parts of their own, in order
};

/// One operand of a pattern: its name ("rd" in "rd:reg"; empty if none),
/// its words, and the brackets around them (0, 1 or 2).
struct PatternOperand {
	std::string name; ///< the operand's name; empty if none
	int depth = 0; ///< its brackets: 0, 1 or 2
	std::vector<PatternWord> words; ///< its words, in order
	int width = 0; ///< a memory operand's, after its brackets: [reg + imm]:32
};

/// An operand pattern: its operands, in order.
using PatternSyntax = std::vector<PatternOperand>;

/// An operand pattern's parse; nothing, with `error` saying where and why,
/// if it doesn't parse.
std::optional<PatternSyntax> parsePattern(std::string_view text, std::string& error);

/// A pattern in the standard spelling: ", " between operands, " + " and
/// " * " inside brackets, nothing around "|", ":" or an address part's
/// parentheses: "rd:reg, [reg + reg * imm + %lo(local|reloc)]".
std::string patternText(const PatternSyntax& pattern);

/// parsePattern, then patternText.
std::optional<std::string> canonicalPattern(std::string_view text, std::string& error);

/// One value in an expansion's operand: a name (an operand's or a
/// register's) or a number, maybe inside an address part ("%hi" in
/// "%hi(value)"); in brackets, `negated` when it follows a "-", `scale`
/// when it follows a "*".
struct ExpansionValue {
	std::string name; ///< an operand's or a register's name; empty for a number
	std::optional<int64_t> number; ///< the number, when the value is one
	std::string part; ///< the address part wrapping it; empty for none
	bool negated = false; ///< it follows a "-"
	bool scale = false; ///< it follows a "*"
	std::string labelRef; ///< "1b", "1f": a step's numbered label, in place of name and number
};

/// One operand of an expansion's instruction: its values inside `depth`
/// brackets (0, 1 or 2); at depth 0, one value.
struct ExpansionOperand {
	int depth = 0; ///< its brackets: 0, 1 or 2
	std::vector<ExpansionValue> values; ///< its values; one at depth 0
};

/// One instruction of a becomes expansion, as written.
struct ExpansionLine {
	std::string label; ///< "1" for "1: AUIPC ...": a numbered label on this step
	std::string mnemonic; ///< the instruction's mnemonic
	std::vector<ExpansionOperand> operands; ///< its operands, in Intel order
	std::string text; ///< the instruction's own text, for messages and displays
};

/// A becomes expansion's parse; nothing, with `error` saying where and
/// why, if it doesn't parse.
std::optional<std::vector<ExpansionLine>> parseExpansion(std::string_view text, std::string& error);

/// Whether `text` is a valid utterance of `language`; if not, `error`
/// says where and why.
bool checkMachineString(MachineLanguage language, std::string_view text, std::string& error);

} // namespace ptasm
