#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/Form.h"

/// The machine file instruction encoding format of E2.T2: fields, formats,
/// modes, operand sets, families (modeSets) and instructions. Loading
/// expands every instruction's forms in memory so each one can be checked
/// exhaustively; the file itself never lists them.
namespace ptasm {

struct SemanticsScope;

/// How a field's bits are filled: a constant, a set value, a register, a number, a PC-relative distance, an address, a scale.
enum class Build : std::uint8_t { con, set, reg, imm, pcrel, addr, scl };

/// One run of a field's bits in the instruction.
struct FieldPiece {
    int bits{}; ///< how many bits
    int lsb{}; ///< the instruction bit its lowest bit goes to
    int valueLsb{}; ///< the bit of the field's value it starts at
};

/// What a pcrel field's operand is: data, a call's target or a jump's.
enum class Target : std::uint8_t { data, call, jump };

/// A named field of a machine file ("fields").
struct FieldDef {
    Build build = Build::con; ///< how its bits are filled
    uint64_t value{}; ///< con only

    /// What a pcrel field's operand is (machine file "target"): data (the
    /// default), a call's target or a jump's. Picks the relocation type
    /// and, for a .GLOBAL label in the same section, whether it relocates.
    Target target = Target::data;
    bool targetWritten = false; ///< "target" given, not defaulted

    /// An imm or addr field the CPU sign-extends (machine file "signed"): its
    /// value must fit as two's complement, and an addr field's relocation
    /// is looked up as "addr<W>:signed" (e.g. R_X86_64_32S), never the
    /// zero-extending "addr<W>".
    bool isSigned = false;
    /// An imm field that takes no negative number (machine file "unsigned").
    bool unsignedOnly = false;
    /// The operand's width, which the field's value is sign-extended to
    /// (machine file "signedFrom").
    std::optional<int> signedFrom;
    /// A high address part whose low part is sign-extended (machine file
    /// "round"): half of its lowest taken bit's unit is added first, as
    /// RISC-V's %hi and OR1K's ha do.
    bool round = false;
    /// The ELF relocation type (machine file "relocation"), for when the
    /// "relocations" lookup by kind and width can't tell this field's
    /// layout from another's. It relocates the whole instruction.
    std::optional<int> relocation;
    /// An address part this field takes that relocates differently (machine file
    /// "parts", plan 0.2:E3.T1): its own ELF type, and the parts it may be
    /// paired with (RISC-V's %pcrel_lo names the label of the instruction
    /// that holds the matching %pcrel_hi or %got_pcrel_hi).
    struct Part {
        std::optional<int> relocation; ///< its own ELF relocation type; none for the field's
        std::vector<std::string> pairedWith; ///< the parts it may be paired with
    };
    std::map<std::string, Part> parts; ///< each address part it takes that relocates differently, by name

    /// A marker (machine file "marker", plan 0.2:E3.A11): an addr field with no
    /// bits, its operand only relocated, by the field's own type (RISC-V's
    /// %tprel_add on add, which names the symbol for the linker).
    bool marker = false;
    /// A pcrel field whose constant operand is the distance itself, not a
    /// target address (machine file "distance", plan 0.2:E2.A5): OR1K's
    /// `l.jal 8`, as its GNU as reads it. A label is still its distance.
    bool distance = false;
    std::vector<FieldPiece> pieces; ///< where its bits go, lowest value bits first

    /// A "con" field whose byte is left out when every other bit of that
    /// byte is 0, unless a register operand requires it (machine file
    /// "optional", plan 0.2:E1.T2: x86's REX prefix).
    bool optional = false;

    /// A reg field's register class (machine file "class", plan 0.3:E20.T29):
    /// the field holds the low bits of the register's number.
    struct Class {
        std::string name;                 ///< as "classes" names it
        std::string members;              ///< its registers as written, for messages
        std::map<uint64_t, int> numbers;  ///< each register's number, by the field's value for it
    };
    std::optional<Class> registerClass; ///< none: the field holds the number as it is
};

/// The value `field`, which has a register class, holds for register
/// `number`; nothing if the register is outside the class.
std::optional<uint64_t> classValue(const FieldDef& field, int64_t number);

/// A named instruction layout ("formats").
struct Format {
    int size{}; ///< its size in bytes
    std::vector<std::string> fields; ///< its fields' names
    std::vector<std::pair<int, int>> zeros; ///< reserved bits that must be 0 ("zeros", or "unused"), inclusive [low, high]
    std::vector<std::pair<int, int>> ignored; ///< reserved bits that don't matter ("ignored"), inclusive [low, high]
};

/// One register or number of an operand: position 0 is op1; part is
/// "reg1", "reg2", "num1" or "num2".
struct OperandPart {
    int position{}; ///< the operand's position: 0 is op1
    std::string part; ///< "reg1", "reg2", "num1" or "num2"
};

/// What a form's checked semantics show (plan 0.2:E5.T1, "What is worked
/// out"): for the writers, which read these rather than the micro-ops.
struct SemFacts {
	std::set<std::string> uses; ///< fixed state read: registers and flags by their list names, R<n>
	std::set<std::string> defs; ///< and written (not PC)

	/// Each operand field's role: "dst", "src" or "srcdst" for a register;
	/// "target" (it becomes PC), "address" (inside a load or store's
	/// address) or "value" for a number.
	std::map<std::string, std::string> roles;
	/// Control flow: "" (none), "jump", "branch" (PC written under if),
	/// "call" (with a link), "return" (PC from the abi link register),
	/// "trap", "eret" (a return from an exception: written, as it reads as a
	/// "jump"). `indirect`: the target is computed from a register. `link`:
	/// the field or register given the return address; a call through a
	/// link field (RV32I's JAL rd) is a jump when that field is the zero
	/// register, which the writers decide per use.
	std::string flow;
	bool indirect = false; ///< the target is computed from a register
	std::string link; ///< the field or register given the return address; empty for none
	std::vector<std::string> loads; ///< "u32", "s8", ... in order
	std::vector<int> stores; ///< widths in bits
	bool sideEffects = false; ///< a trap, halt, fence, a helper with side effects, or a write to a register in a space
	std::vector<std::string> commutes; ///< two register fields that may swap; empty if none
	std::string move; ///< "reg" or "imm" for a plain copy; empty otherwise
	std::map<std::string, Target> targets; ///< each pcrel field the form jumps or calls to
};

/// The fully resolved encoding of one instruction form.
struct Encoding {
    std::string formatName; ///< empty for an inline layout
    Format format; ///< the layout
    std::map<std::string, uint64_t> setValues; ///< each set field's value
    std::map<std::string, OperandPart> operandFields; ///< which operand part fills each field
    std::set<std::string> hint;    ///< the operand fields that, at 0, make the form a HINT (machine file "hint")
    std::set<std::string> nonzero; ///< the reg and imm fields that must not be 0 (machine file "nonzero")
    std::vector<uint8_t> bytes; ///< a literal-bytes override; empty otherwise

    /// What it does (plan 0.2:E5.T1), checked and in the standard spelling;
    /// nothing when the machine file doesn't say.
    std::optional<std::string> semantics;
    /// How many instructions after it run before its jump takes effect.
    int delaySlot{};
    /// The lowest privilege mode that may run it (plan 0.3:E1.T1), a mode
    /// the system file names; empty for the highest (`"privileged": true`);
    /// nothing when any mode may.
    std::optional<std::string> privileged;
    /// What its semantics show, overrides applied; empty without semantics.
    SemFacts facts;
    /// Each pcrel field's target: worked out from the semantics, else the
    /// instruction's or the field's "target".
    std::map<std::string, Target> targets;
    /// A form that isn't allowed, and the message a line taking it gets
    /// (plan 0.2:E1.A2: `%rsp` as an index); nothing else is set.
    std::optional<std::string> error;
    /// With an optional field (FieldDef::optional): its name, and this
    /// encoding without that field's byte, the bits after it moved down.
    std::string optionalField;
    std::shared_ptr<const Encoding> withoutOptional; ///< this encoding without the optional field's byte; null when it has none
};

/// A pseudo-instruction (machine file "becomes", plan 0.2:E5.T1): its named
/// operands, the forms it accepts, and its expansions, tried in order.
/// Each expansion is compiled when the file loads into a macro (plan
/// 0.2:E5.T4): real instructions whose operands are bound to the line's,
/// checked against every form the pseudo-instruction accepts.
struct Pseudo {
    std::vector<std::string> names; ///< one per operand position
    std::set<Form> forms; ///< the forms it accepts

    /// A form of a real instruction written as others (plan 0.2:E2.T2,
    /// RISC-V's `jalr rs`): only a line of one of `forms` expands; the
    /// instruction's other forms encode as usual.
    bool partial = false;
    std::vector<std::string> formTexts; ///< as -I --semantics lists them

    /// A number in a step's operand: the line's operand `operand` (its
    /// terms), or `value`; subtracted when `negated`. Or the address of
    /// step `step`, written as its numbered label (`labelRef`, "1b").
    struct StepTerm {
        std::optional<size_t> operand; ///< the line's operand whose terms these are; none for a constant
        int64_t value{}; ///< the constant
        bool negated = false; ///< it is subtracted
        std::string labelRef; ///< a step's numbered label ("1b"), in place of the operand
        size_t step{}; ///< the step whose address the label names
    };
    /// One operand of a step, in brackets `depth` deep. `whole`: the line's
    /// operand as written, given `part` if not empty. Otherwise its
    /// register (the line's operand `regOperand`'s, the fixed `reg`, or
    /// the PC) and its numbers, `part` of them.
    struct StepOperand {
        int depth = 0; ///< its brackets: 0, 1 or 2
        std::optional<size_t> whole; ///< the line's operand used whole; none otherwise
        std::string part; ///< the address part given to its numbers; empty for none
        std::optional<size_t> regOperand; ///< the line's operand whose register this is; none otherwise
        std::optional<int> reg; ///< a fixed register's number; none otherwise
        std::optional<uint16_t> regEntry; ///< the register-list entry `reg` was written as
        std::string regText; ///< and as written
        bool pc = false; ///< the register is the PC
        std::vector<StepTerm> terms; ///< its numbers' terms
    };
    /// One real instruction of an expansion.
    struct Step {
        std::string mnemonic; ///< its mnemonic
        std::vector<StepOperand> operands; ///< its operands, in Intel order

        /// Written with a numbered label ("1: AUIPC ..."): each expansion
        /// places a label of its own there, which only its steps can name.
        bool labelled = false;
        /// Per form of the pseudo-instruction, the real form it is encoded
        /// as, found when the file loads.
        std::map<Form, Form> forms;
    };

    /// One expansion, tried in order; the last always applies.
    struct Alternative {
        /// fits(name, bits) / fitsu(name, bits), or of an address part of
        /// the operand, fitsu(%lo(name), 0); none for the general one.
        std::string test; ///< "fits", "fitsu", "constant" or "isPic" (no operand); empty: always
        size_t operand{}; ///< which operand it tests
        std::string part; ///< "%lo": the bits that part keeps, as its field in the expansion keeps them
        int bits{}; ///< the width the test checks against
        std::vector<std::string> lines; ///< real instructions, Intel order, as written
        std::vector<Step> steps; ///< the same, compiled

        /// For a test of a part: per form of the pseudo-instruction, the
        /// field that keeps that part in the step that uses it.
        std::map<Form, std::string> partField;
        /// One relocation for the whole sequence (plan 0.2:E3.T1), at its
        /// first instruction: the elf.relocations key ("sequence:call") and
        /// the operand it is against; empty for none.
        std::string relocation;
        size_t relocationOperand{}; ///< the operand the sequence's relocation is against
    };
    std::vector<Alternative> alternatives; ///< the expansions, in order
};

/// What fills each operand field of a step's encoding, in `from`'s
/// notation: "op1.reg1" (the pseudo-instruction's first operand's
/// register), "R0", "%hi(op2.num1)", "op3.num1 + 4".
std::map<std::string, std::string> stepBindings(const Pseudo::Step& step, const Encoding& encoding);

/// Whether an alternative can be chosen for `form`: a "when" passes only on
/// a known constant, so a tested alternative applies only where its
/// operand is a number (plan 0.2:E3.A13: LLA's label forms skip LI's tests).
bool appliesTo(const Pseudo::Alternative& alternative, const Form& form);

/// What one operand of a source line supplies, by part.
struct OperandValues {
    std::vector<int64_t> registers; ///< its registers' numbers, by index
    std::vector<int64_t> numbers; ///< its numbers' values, by index
};

/// A compressed form an instruction may be written as (plan 0.3:E20.T106):
/// one "same" entry of the compressed mnemonic.
struct Compression {
    /// The compressed form's mnemonic.
    std::string mnemonic;
    /// The instruction it means; its operands index the compressed form's.
    Pseudo::Step same;
    /// The instruction's two operand positions that may swap ("commutes").
    std::optional<std::pair<size_t, size_t>> swap;
};

/// Every instruction of a machine file, each form expanded and checked when it loads.
class InstructionSet {
public:
    /// `names` gives what semantics may name beyond the form's fields (the
    /// register list, the helpers); without it, semantics aren't read.
    void load(const nlohmann::json& json, Problems& problems, const SemanticsScope* names = nullptr);

    /// The encoding of a mnemonic's form; nullptr for none.
    [[nodiscard]] const Encoding* find(const std::string& mnemonic, const Form& form) const;
    /// Every form of an instruction, with its encoding; nullptr for none.
    [[nodiscard]] const std::map<Form, Encoding>* formsMap(const std::string& mnemonic) const;
    /// Whether any form names a width (plan 0.2:E1.T2: reg32, imm8,
    /// [reg + imm]:32); only then is a line's form matched by them.
    [[nodiscard]] bool usesWidths() const { return anyWidths; }
    /// Whether any mnemonic has compressed forms (the "c" model is on).
    [[nodiscard]] bool compresses() const { return !compressionMap.empty(); }
    /// The compressed forms of a base mnemonic; nullptr for none.
    [[nodiscard]] const std::vector<Compression>* compressions(const std::string& mnemonic) const;
    /// The first "same" instruction of a compressed mnemonic; nullptr otherwise.
    [[nodiscard]] const Pseudo::Step* sameOf(const std::string& mnemonic) const;
    /// The same, for a form written as a machine file writes it.
    [[nodiscard]] const Encoding* find(const std::string& mnemonic, std::string_view form) const;
    /// Whether the machine file has the mnemonic.
    [[nodiscard]] bool hasMnemonic(const std::string& mnemonic) const;
    /// Its forms as a machine file writes them, in text order.
    [[nodiscard]] std::vector<std::string> formsOf(const std::string& mnemonic) const;
    /// Every mnemonic, in name order.
    [[nodiscard]] std::vector<std::string> mnemonics() const;
    /// How many forms there are in all.
    [[nodiscard]] size_t formCount() const;
    /// A field by name; nullptr for none.
    [[nodiscard]] const FieldDef* field(const std::string& name) const;
    /// A pseudo-instruction's expansions; nullptr for a real instruction.
    [[nodiscard]] const Pseudo* pseudo(const std::string& mnemonic) const;
    /// Every pseudo-instruction, by mnemonic.
    [[nodiscard]] const std::map<std::string, Pseudo>& pseudos() const { return pseudoMap; }
    /// The name of some field of this kind, or "" if there is none.
    [[nodiscard]] std::string fieldOfKind(Build build) const;

    /// Builds the instruction's bytes; false with `problem` set if a value
    /// doesn't fit its field.
    bool encode(const Encoding& encoding, const std::vector<OperandValues>& operands, std::vector<uint8_t>& out,
                std::string& problem) const;

private:
    void addShortForm(Encoding& encoding, const std::string& context, Problems& problems);
    bool anyWidths = false;
    std::map<std::string, std::vector<Compression>> compressionMap; ///< by base mnemonic
    std::set<std::string> spaces; ///< the register spaces' names, each a word in a form (plan 0.2:E1.A5)
    std::map<std::string, FieldDef> fields;
    std::map<std::string, std::map<Form, Encoding>> encodings; ///< mnemonic -> form -> encoding
    std::map<std::string, Pseudo> pseudoMap; ///< mnemonic -> its "becomes"
};

/// The registers and numbers an operand mode supplies, in index order:
/// registers as written, numbers with the displacement before the scale.
struct ModeParts {
    int registers{}; ///< how many registers it supplies
    int numbers{}; ///< how many numbers it supplies
};
/// What an operand mode written as text supplies.
ModeParts partsOf(const std::string& mode, const std::set<std::string>& spaces = {});

/// Whether an operand number fits a field: everything above the kept top
/// bit is all 0s, or that bit and everything above it are all 1s.
bool fitsField(const FieldDef& field, int64_t value);
/// The value a "signedFrom" field holds for `value`: nothing if `value` isn't
/// a number of that width that equals the field's value sign-extended to it.
std::optional<int64_t> signExtendedNumber(const FieldDef& field, int64_t value);
/// Whether a signed distance (a pcrel value) fits: two's complement only,
/// low bits below the field's first taken bit zero.
bool fitsDistance(const FieldDef& field, int64_t value);

/// Writes a value's bits into the field's place in `bytes`.
void placeField(const FieldDef& field, uint64_t value, std::vector<uint8_t>& bytes);

/// Expands the `|` shorthand: "[pc + imm|reloc]" -> "[pc + imm]", "[pc + reloc]".
std::vector<std::string> expandAlternatives(const std::string& text);

} // namespace ptasm
