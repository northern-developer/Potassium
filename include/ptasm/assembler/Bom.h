#pragma once
#include <memory>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/assembler/SymbolTable.h"

// The instruction/operand data model (ArgType/Term/Operand/
// Relocation/Statement) lives here, below Assembler.h, not the other way
// around: Assembler.h needs Section (so it can hold `std::vector<Section>
// sections` as a member), and Section needs Statement/Relocation -- putting
// the data model in Assembler.h would make the two headers include each
// other. Assembler.h includes this one.

enum class ArgType : std::uint8_t {none, reg, registerIndirect, immediate, direct, indexed, indexedIndirect, relative, relativeIndirect};

// Classifies which of an operand's two occurrence axes a given ArgType
// has a meaningful value for: "reg" (value holds a real register
// number) and/or "val" (terms[0] holds a real value, post-
// Assembler::processImmediates' own collapse). `indexed`/
// `indexedindirect`/`relativeindexed` have both simultaneously (a
// register *and* a displacement).
struct ArgAxes {
    bool hasReg = false;
    bool hasVal = false;
};

inline ArgAxes classifyArgType(ArgType type) {
    switch (type) {
        case ArgType::reg:
        case ArgType::registerIndirect:
            return {.hasReg = true, .hasVal = false};
        case ArgType::immediate:
        case ArgType::direct:
        case ArgType::relative:
            return {.hasReg = false, .hasVal = true};
        case ArgType::indexed:
        case ArgType::indexedIndirect:
        case ArgType::relativeIndirect:
            return {.hasReg = true, .hasVal = true};
        case ArgType::none:
        default:
            return {};
    }
}

// One operand of an expression like "msg + 4 - BIAS": a name (label
// non-empty) or a number. `negated` means it is subtracted.
struct Term{
	std::string label;
    int64_t value{};
    bool negated = false;
};

// An operand's address: a symbol plus a constant.
struct SymbolRef {
	std::string symbol; // as written for a linker (its as-defined spelling)
	int64_t addend{};   // the constants (numbers and .EQU names), folded
	// Defined in the operand's own section (mode "local"), so a pcrel
	// reference to it can be resolved here.
	bool local = false;
	// .GLOBAL: it may be interposed at link time, so a call or data
	// reference to it relocates even from its own section.
	bool global = false;
	// A data item's "A - B", B a label in the item's own section (a jump
	// table's `.long .LBB2_1-.LJTI2_0`): PC-relative, `addend` holding
	// "constants - B", the slot's own address added when it is written.
	bool fromHere = false;
	// A data item's "A - B", A and B in different sections (or either
	// undefined), for a machine file with "add"/"sub" relocations (plan
	// 0.2:E3.A12): B, the symbol of the pair's second half; `symbol` is
	// A and `addend` the constants. None for any other shape.
	std::optional<std::string> subtracted;
};

struct Operand{
	public:
	ArgType type = ArgType::none;
    std::string label;
    int64_t value = 0;
	std::vector<Term> terms;

	// Which written operand this came from, counted from 0 in Intel order
	// (a machine file's "op1" is 0; AT&T's last operand is 0). A scaled-index
	// operand is two Operand entries with the same position
	// (base+displacement, index+scale).
	size_t operand{};

	// The part of an address the number is, as written but lower case:
	// "%hi" for "%hi(msg)", "lo" for "lo(msg)". Empty for a whole number.
	std::string part;

	// Set by OperandClassifier::resolveOperands when the operand is one
	// address label (or .EXTERN symbol) plus or minus constants, e.g.
	// "msg + 4": what an addr/pcrel field needs a relocation against. The
	// linker, not the assembler, decides a relocatable object's final
	// addresses -- even for same-file references. Empty: a plain constant
	// to bake in as-is.
	std::optional<SymbolRef> symbolRef;

	// The register-list entry a register operand was written as (an index
	// into Machine::registers); empty when written as R<n>, or with no
	// list. `value` keeps the register's number (plan 0.2:E1.T1).
	std::optional<uint16_t> regEntry;

	// Intel's width word before a memory operand ("dword" in `dword ptr
	// [rbp - 4]`), as written, and the width the machine file gives it
	// (plan 0.2:E1.T2); 0 when none.
	std::string widthWord;
	int bits = 0;
};

// A field or data slot the linker must fill in: `size` bytes at
// `offset` (from the start of its Statement's bytes) need `symbol`'s
// final value, rather than what the encoder wrote there. Recorded by the
// encoder, the only part that knows which bytes a field landed in; each
// writer's check decides whether its format can hold it. `type` is the
// ELF relocation type from elf.relocations (a plain int, so this
// header needn't pull in <elf.h>), empty when the machine file has none for
// `kind`. `addend` is 0 for an absolute reference and typically -size for
// a PC-relative one, whose base is the address after the field.
//
// An empty `symbol` means no symbol (ELF symbol index 0): `addend` alone
// is the target, e.g. a PC-relative field given a fixed address.
struct Relocation {
	size_t offset{};
	std::optional<int> type;
	// The elf.relocations key looked up: "addr32", "pcrel32:call", ...
	std::string kind;
	int64_t addend{};
	int size{};
	std::string symbol;
	// An absolute reference (an addr field or data slot), not PC-relative.
	bool absolute{};
	// The field is whole bytes, byte-aligned; ELF can't relocate one that
	// isn't.
	bool aligned = true;
	// Set when the field names its own type (machine file "relocation"): the
	// relocation is then the whole instruction (`offset` 0, `size` its
	// bytes), and these are the field's bits in it, in the stored byte
	// order. A RELA object clears them and keeps the rest.
	std::vector<std::uint8_t> fieldMask;
	// Against `symbol` itself, even a local one (plan 0.2:E3.T1): a
	// RISC-V %pcrel_lo names its %pcrel_hi's label, which the linker
	// finds by that symbol, never by a section symbol and an addend.
	bool namesSymbol = false;
};

// The kinds of line that become bytes; what they share is in Statement.

// .BYTE and strings: the bytes as written.
struct Bytes {};

struct Instruction {
	std::string mnemonic;
	// The operand form ("reg, [reg + imm]") its encoding was chosen for.
	ptasm::Form form;
	// As written, in Intel order; an AT&T scaled index is two entries.
	std::vector<Operand> operands;
	// The operation's width from an AT&T suffix (`movl`: 32) or an alias
	// (plan 0.2:E1.T2); 0 when the mnemonic gives none.
	int width = 0;
	// A memory operand's width an alias gives (`movsbl`: 8); 0 for none.
	int memoryWidth = 0;
	// Each operand position's value when it is a constant pass 1 knows
	// (a number, an earlier .EQU/.SET), for a form chosen by value range
	// (imm8); kept for pass 2, so the size chosen then stays.
	std::vector<std::optional<int64_t>> constants;
    /// A compressed jump or branch's 32-bit instruction, taken by the layout
    /// when its target is out of reach or elsewhere (plan 0.3:E20.T106).
    std::shared_ptr<const Instruction> wide = nullptr;
};

// .WORD/.LONG/.QUAD/.ADDR: each operand fills one slot of `slotBytes`
// bytes; an .ADDR slot's value must also fit machine.description.addressBits.
struct Data {
	int slotBytes{};
	bool addressSlot = false;
	std::vector<Operand> operands;
};

// .SPACE and .ALIGN padding: reserved zero bytes, which a .bss section can
// hold without storing any file bytes.
struct Reserve {};

struct Statement {
	std::variant<Bytes, Instruction, Data, Reserve> kind;
	int64_t address{};
	// An instruction's is chosen with its form before its bytes exist.
	size_t size{};
	std::vector<std::uint8_t> bytes;
	// 1-based source line this Statement was built from.
	size_t lineNumber{};
	// What this line needs a linker for, recorded while encoding; each
	// output format's check reports what it can't hold.
	std::vector<Relocation> relocations;
	// .EXTERN names its operands use.
	std::vector<std::string> externReferences;
	// Operands naming more than one address, like "a + b": no single
	// relocation can hold them.
	std::vector<std::string> unrelocatableExpressions;
	// For one instruction of a pseudo-instruction's expansion (machine file
	// "becomes", plan 0.2:E5.T1): which it came from and its part, k of
	// n, so a listing prints the source once and a disassembler can name
	// the pseudo-instruction.
	struct Expansion {
		std::string mnemonic;
		size_t part{};
		size_t parts{};
		// On the first part, the whole sequence's one relocation (plan
		// 0.2:E3.T1, RISC-V's call): its elf.relocations key, and the
		// operand it is against, resolved as the line's own are.
		std::string relocation;
		// One relocation covers every step, so none may change size (0.3:E20.T106).
		bool covered = false;
		std::optional<Operand> target;
	};
	std::optional<Expansion> expansion;
};

[[nodiscard]] inline Instruction* instructionOf(Statement& line) { return std::get_if<Instruction>(&line.kind); }
[[nodiscard]] inline const Instruction* instructionOf(const Statement& line) { return std::get_if<Instruction>(&line.kind); }
[[nodiscard]] inline Data* dataOf(Statement& line) { return std::get_if<Data>(&line.kind); }
[[nodiscard]] inline const Data* dataOf(const Statement& line) { return std::get_if<Data>(&line.kind); }
[[nodiscard]] inline bool isReserved(const Statement& line) { return std::holds_alternative<Reserve>(line.kind); }
// A sequence's one relocation target (plan 0.2:E3.T1), on its first part.
[[nodiscard]] inline Operand* sequenceTarget(Statement& line) {
	if (!line.expansion.has_value() || !line.expansion.value().target.has_value()) {
		return nullptr;
	}
	return &line.expansion.value().target.value();
}
[[nodiscard]] inline const Operand* sequenceTarget(const Statement& line) {
	if (!line.expansion.has_value() || !line.expansion.value().target.has_value()) {
		return nullptr;
	}
	return &line.expansion.value().target.value();
}
// An instruction's or data line's operands; none for the other kinds.
[[nodiscard]] inline std::vector<Operand>* operandsOf(Statement& line) {
	if (Instruction* instruction = instructionOf(line)) {
		return &instruction->operands;
	}
	Data* slots = dataOf(line);
	return slots != nullptr ? &slots->operands : nullptr;
}
[[nodiscard]] inline const std::vector<Operand>* operandsOf(const Statement& line) {
	if (const Instruction* instruction = instructionOf(line)) {
		return &instruction->operands;
	}
	const Data* slots = dataOf(line);
	return slots != nullptr ? &slots->operands : nullptr;
}

// See docs/BOM.md for the design. One contiguous run of Statements
// sharing a section. A new Section starts at a `.section` directive
// (named explicitly, via Assembler::openSection) or a bare `.ORG` (via
// Assembler::openOrgSection; named lazily -- `sectionName` stays empty
// until Assembler::getBom() finalizes it: ".text" for a lone one,
// "ORG_0"/"ORG_1"/... once a second exists). Never empty: both
// openSection/openOrgSection reuse the current section in place while it's
// still empty, and getBom() filters any that remain.
// The conventional names whose sections hold no file bytes (ELF
// SHT_NOBITS): ".bss" and ".bss.<anything>", and thread-local storage's
// ".tbss" and ".tbss.<anything>" (plan 0.2:E3.A11).
inline bool isBssSectionName(const std::string& name) {
	return name == ".bss" || name.starts_with(".bss.") || name == ".tbss" || name.starts_with(".tbss.");
}

// Thread-local storage by name (ELF SHF_TLS), as GNU as and llvm-mc take
// it: .tbss* and .tdata*.
inline bool isTlsSectionName(const std::string& name) {
	auto const named = [&name](const std::string& prefix) { return name == prefix || name.starts_with(prefix + "."); };
	return named(".tbss") || named(".tdata");
}

// Whether a section holds code (ELF SHF_EXECINSTR): every name but the
// conventional data ones -- .data*, .rodata*, .bss*, .tdata*, .tbss* --
// so ORG_n sections too.
inline bool isCodeSectionName(const std::string& name) {
	auto const named = [&name](const std::string& prefix) { return name == prefix || name.starts_with(prefix + "."); };
	return !isBssSectionName(name) && !named(".data") && !named(".rodata") && !isTlsSectionName(name);
}

struct Section {
	std::string sectionName;
	int64_t address{};
	// Opened by a bare .ORG (or an empty section .ORG claimed): its
	// address is the one .ORG asked for -- a requested load address, not
	// a binding one. ELF records it in sh_addr, which linkers don't use;
	// bin/hex/srec honor it literally (see BinWriter's -p/--pad).
	bool startedByOrg{};
	// An absolute section (unnamed, or started by .ORG): its labels hold
	// fixed addresses. A named section's labels are section-relative.
	bool isAbsolute{};
	// The largest .ALIGN used in this section (ELF sh_addralign).
	int64_t alignment = 1;
	std::vector<Statement> lines;
	// GAS's .section flags, type and entry size (plan 0.2:E2.T1); none when
	// only named, so its type and flags follow the name. A section given
	// them is kept even if empty (.note.GNU-stack).
	std::optional<std::string> flags;
	std::string type;
	int64_t entsize{};
};

// The section's relocations a linker can apply (byte-aligned ones), with
// offsets from the section's start, in line order.
inline std::vector<Relocation> sectionRelocations(const Section& block) {
	std::vector<Relocation> result;
	for (const Statement& line : block.lines) {
		for (const Relocation& reloc : line.relocations) {
			if (reloc.aligned) {
				Relocation shifted = reloc;
				shifted.offset += static_cast<size_t>(line.address - block.address);
				result.push_back(shifted);
			}
		}
	}
	return result;
}

// A source line the listing reports beyond its bytes: a label, a constant
// set by .EQU or .SET, or a switch to a section (.ORG, .SECTION, .TEXT,
// ...). A label's address is its symbol's (Bom::symbols).
struct ListingNote {
	enum class Kind : std::uint8_t { equ, set, section, label };
	size_t lineNumber{};
	Kind kind = Kind::equ;
	std::string name;
	int64_t value{};
	size_t section{}; // section switch: the `sections` index it switched to; label: its section
};

// The whole build: what every ObjectWriter sees and nothing else. main
// creates it with the Machine moved in (the Bom owns it); Assembler reads
// the Machine from it while assembling and fills in the rest
// (Assembler::getBom).
// One function's unwind information (plan 0.2:E4.T3), from its .cfi_*
// lines: its extent in `section` (byte offsets from the section's
// start) and each rule at its offset, in source order. `reg` is a DWARF
// register number.
struct FrameRule {
	enum class Op : std::uint8_t { defCfa, defCfaOffset, defCfaRegister, offset, restore, rememberState, restoreState };
	Op op = Op::defCfaOffset;
	size_t offset{};
	int reg{};
	int64_t value{};
	size_t line{}; // its source line, for a rule the frame can't encode
};
struct Frame {
	size_t section{};
	size_t start{};
	size_t end{};
	std::vector<FrameRule> rules;
};

struct Bom {
	Machine machine;
	// Not populated yet -- Assembler has no way to learn its own source
	// file's path today (only main.cpp does). Left default-empty until
	// an exporter actually needs it.
	std::filesystem::path sourcePath;
	std::vector<Section> sections;
	// Every name the source defines or declares, with section indices
	// matching `sections` (an ET_REL symbol's value is section-relative).
	SymbolTable symbols;
	// The source as written, one entry per line, and the notes the
	// listing prints beside it (ListingWriter).
	std::vector<std::string> sourceLines;
	std::vector<ListingNote> listingNotes;
	// GAS's .file (an ELF FILE symbol) and .ident (each a line of .comment).
	std::string fileName;
	std::vector<std::string> idents;
	// The .cfi_* frames, and where .cfi_sections puts them: .eh_frame, as
	// GNU as and llvm-mc do by default, and/or .debug_frame.
	std::vector<Frame> frames;
	bool ehFrame = true;
	bool debugFrame = false;
	// .attribute's build attributes, by tag (plan 0.2:E2.T2): a number or a
	// string. The machine file's elf.attributes names the section.
	std::map<int, std::variant<uint64_t, std::string>> attributes;
};
