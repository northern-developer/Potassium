#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"

constexpr int kBitsPerByte = 8;        // bit width used when packing/printing a byte
constexpr int kByteMask = 0xFF;        // mask to the low byte after int-promotion
constexpr int kMaxFieldBits = 64;      // widest Field a machine file may declare (int64_t storage)
constexpr int64_t kMaxScale = 8;       // largest SIB scale: 1, 2, 4 or 8

// A pcrel operand's target address, and how far the CPU's PC is past
// the field's first byte.
struct PcrelTarget {
    int64_t target{};
    int64_t pcFromField{};
};

// A relocated field's bits within the instruction.
struct FieldLayout {
    int bits{};
    int opLow{};
};

// A pcrel field being written: its name and definition, the form's
// encoding, the operand that fills it and where its bits are.
struct PcrelField {
    const std::string* name = nullptr;
    const ptasm::FieldDef* field = nullptr;
    const ptasm::Encoding* encoding = nullptr;
    const Operand* arg = nullptr;
    FieldLayout layout;
};

// How one of an instruction's forms matches a line's, or nothing.
struct FormMatch {
    bool fallback = false; // a "local" number taken by a "reloc" form
    int named = 0;         // how many registers the form names
    int specific = 0;      // how many widths the form names
};

// One of an instruction's forms, with its encoding, as matchForm tries it.
struct Candidate {
    const ptasm::Form* candidate = nullptr;
    const ptasm::Encoding* encoding = nullptr;
};

// Encodes one line at a time: picks a form's encoding, writes each field,
// records the relocations a field needs.
class Encoder {
public:
    // With relaxation (plan 0.2:E3.T2): the line, and each operand's local
    // target address, so a form whose pcrel field can't reach is passed over.
    struct Reach {
        const Statement* line = nullptr;
        std::vector<std::optional<int64_t>> targets;
        // Relaxation's first pass: a number whose value isn't known yet
        // takes the smallest form, to grow later, as llvm-mc does.
        bool optimistic = false;
    };
    // Whether a label difference in a data slot of `bits` is written as a
    // pair, its "add" and "sub" relocations (plan 0.2:E3.A12).
    [[nodiscard]] bool pairsDifferences(int bits) const {
        return relocationType(bits, "add").has_value() && relocationType(bits, "sub").has_value();
    }
private:
	const Cpu* cpu = nullptr;         // set by Assembler's constructor
	const Machine* machine = nullptr; // the Bom's, likewise
	bool verbose = false; // gates computeSize()/encode()'s debug trace prints; set via Assembler::setVerbose
	Diagnostics* diagnostics = nullptr; // set by Assembler's constructor
	// The relocation type for a field of this kind and width, if the
	// machine file gives one.
	[[nodiscard]] std::optional<int> relocationType(int bits, const std::string& kind) const;
	// The encoding a form selects: its own, or for a "local" operand
	// with no "local" form, the "reloc" one.
	[[nodiscard]] const ptasm::Encoding* findEncoding(const std::string& mnemonic, const ptasm::Form& form) const;
	[[nodiscard]] const ptasm::Encoding* findAnyEncoding(const std::string& mnemonic, const ptasm::Form& form) const;
	void reportMissingForm(const Statement& line) const;
	bool writeField(const std::string& name, const ptasm::Encoding& encoding, Statement& line);
	// `where.target` is the PC here, `where.pcFromField` its distance past the field.
	void recordSequenceRelocation(Statement& line) const;
	bool pcrelValue(PcrelField site, PcrelTarget where, int64_t& value, Statement& line);
	// Where a field's relocation goes: the field itself, or with its own
	// "relocation" type, the whole instruction.
	[[nodiscard]] static FieldLayout relocatedLayout(const ptasm::FieldDef& field, const Statement& line);
	// Gives the relocations writeField recorded from `from` on the field's
	// own type, and the field's bits as their fieldMask.
	// `type`: the field's own, or its address part's (FieldDef::parts).
	static void markOwnRelocations(const ptasm::FieldDef& field, std::optional<int> type, size_t from,
	                               Statement& line);
	// A high address part written so far in this section, by its line's
	// address (plan 0.2:E3.T1): the part, the distance it holds, and
	// whether it was relocated.
	struct HighPart {
	    std::string part;
	    int64_t value{};
	    bool relocated = false;
	};
	std::map<int64_t, HighPart> highParts;
	// A section's first sweep leaves a %pcrel_lo whose %pcrel_hi comes
	// later for a second (GNU as and llvm-mc take either order).
	bool deferUnpaired = false;
	bool deferred = false;
	// A low part paired with a high one (RISC-V's %pcrel_lo(1b)): the
	// high part's distance if it was resolved here, else 0 and a
	// relocation against the label itself.
	bool addrValue(const ptasm::FieldDef& field, const Operand& arg, FieldLayout layout, int64_t& value,
	               Statement& line);
	bool pairedValue(const ptasm::FieldDef::Part& paired, const Operand& arg, FieldLayout layout, int64_t& value,
	                 Statement& line);
	// Stores an address part's bits (arg.part, e.g. "%hi"), rounded if the
	// field says so; false, reported, if the address doesn't fit.
	bool storePart(const ptasm::FieldDef& field, const Operand& arg, int64_t value, Statement& line,
	               const std::function<void(uint64_t)>& store);
	// False, reported, for a `value` of 0 in one of the form's "nonzero"
	// fields.
	bool zeroAllowed(const std::string& name, const ptasm::Encoding& encoding, int64_t value, const Statement& line);
	// Whether a number fits its field, `value` made the field's own ("signedFrom").
	bool fitNumber(const std::string& name, const ptasm::FieldDef& field, int64_t& value, const Statement& line);
	// A reg field with a register class: false, reported, for a register
	// outside it.
	bool storeClassRegister(const ptasm::FieldDef& field, const Operand& arg, const Statement& line,
	                        const std::function<void(uint64_t)>& store);
	// Bytes from the line's start to the field's first byte, in memory order.
	[[nodiscard]] int fieldStartOffset(int lsb, int bits, const Statement& line) const;
	[[nodiscard]] bool resolvesGlobalJump(ptasm::Target target) const;
	// The best of an instruction's forms for a line's: nullptr for none.
	// `constants` (each position's, when known) decide the sized numbers
	// (imm8); without them, any such form may match.
	// `instruction` (nullptr when not known) gives the constants, and the
	// registers a form that names one is checked against.
	[[nodiscard]] const ptasm::Form* matchForm(const std::string& mnemonic, const ptasm::Form& form,
	                                           const Instruction* instruction, const Reach* reach = nullptr,
	                                           size_t atLeast = 0) const;
	// Whether each pcrel field of the candidate reaches its local target.
	[[nodiscard]] bool reaches(const ptasm::Encoding& encoding, const Reach& reach) const;
	[[nodiscard]] bool passesReach(const ptasm::Encoding& encoding, const Reach& reach, size_t atLeast) const;
	[[nodiscard]] bool candidateMatches(Candidate candidate, const ptasm::Form& form, const Instruction* instruction,
	                                    const std::vector<std::vector<std::pair<int, int>>>& registers,
	                                    FormMatch& match, const Reach* reach = nullptr) const;
	// The encoding a line is written with: `full`, or its version without
	// the optional field's byte when every other bit there is 0 and no
	// register operand requires it (plan 0.2:E1.T2).
	[[nodiscard]] const ptasm::Encoding* actualEncoding(const ptasm::Encoding* full, const Statement& line) const;
	[[nodiscard]] bool optionalByteClear(const ptasm::Encoding& full, const Statement& line) const;
	// The register a form names: its number and width; nothing if unknown.
	[[nodiscard]] std::optional<std::pair<int, int>> namedRegister(const std::string& name) const;
public:
    void setCpu(const Cpu& value, const Machine& machineValue) {
        cpu = &value;
        machine = &machineValue;
    }
    void setVerbose(bool value) { verbose = value; }
    // Lines are encoded a section at a time; a paired part looks only in its own.
    void startSection() { highParts.clear(); }
    // Encodes the line; true when it names a paired part not yet written,
    // to be encoded again with encodeAgain once its section has been.
    bool encodeFirst(Statement& line) {
        deferUnpaired = true;
        deferred = false;
        encode(line);
        deferUnpaired = false;
        return deferred;
    }
    void encodeAgain(Statement& line) {
        line.relocations.clear();
        encode(line);
    }
    void setDiagnostics(Diagnostics& value) { diagnostics = &value; }

    [[nodiscard]] bool bigEndian() const { return machine->description.byteOrder == ByteOrder::big; }
    [[nodiscard]] bool hasEncoding(const std::string& mnemonic, const ptasm::Form& form) const;
    // The space of the register a number was written as (plan 0.2:E1.A5:
    // `SR`, read as its index); "" for any other operand.
    [[nodiscard]] std::string registerSpace(const Operand& arg) const;
    // Widths (plan 0.2:E1.T2): whether the machine file names any; a
    // register operand's width; and the instruction's form `form` (the
    // line's, with its widths) matches best -- the form itself if none.
    [[nodiscard]] bool usesWidths() const { return cpu->isa().usesWidths(); }
    [[nodiscard]] int registerBits(const Operand& arg) const;
    // `atLeast`: forms smaller than that are passed over (a size only grows).
    [[nodiscard]] ptasm::Form chooseForm(const Instruction& instruction, const ptasm::Form& form,
                                         const Reach* reach = nullptr, size_t atLeast = 0) const;
    // The size a line takes in `form`.
    [[nodiscard]] size_t sizeOf(const Statement& line, const ptasm::Form& form) const;
    // Compression (plan 0.3:E20.T106). The instruction as `entry`'s form,
    // with the number of operands it fixes; nothing if it doesn't match or
    // a register or number doesn't fit. `swapped`: the commuting pair swapped.
    [[nodiscard]] std::optional<std::pair<Instruction, size_t>> compressed(
        const Instruction& instruction, const std::vector<std::optional<int64_t>>& constants,
        const ptasm::Compression& entry, bool swapped) const;
    // Whether a form of the mnemonic has a pc-relative field.
    [[nodiscard]] bool hasTarget(const std::string& mnemonic) const;
    // Whether the line's compressed jump reaches: a local target in range.
    [[nodiscard]] bool fitsTargets(const Statement& line, const ptasm::Form& form,
                                   const std::vector<std::optional<int64_t>>& targets) const;
    // Whether operand `position` of that form fills a call or jump field.
    [[nodiscard]] bool feedsBranch(const std::string& mnemonic, const ptasm::Form& form, size_t position) const;
    // Both use line.form (set by Assembler): computeSize picks the
    // encoding and its size; encode writes the bytes once every operand
    // is resolved.
    bool computeSize(Statement& line);
    bool encode(Statement& line);
    // Writes a data line's slots (Data::slotBytes), with relocations.
    bool encodeData(Statement& line);

    // Records a relocation for a field encode just wrote (see
    // Statement::relocations): `kind` is "addr", "addr:signed", "pcrel",
    // "pcrel:call" or "pcrel:jump", sized by the field.
    void recordRelocation(const std::string& relocSymbol, FieldLayout layout, const std::string& kind,
                          int64_t addend, Statement& line);
    // A pcrel field's relocation, if it needs one: a fixed `target`
    // address, a "reloc" operand, or a part through the GOT (`viaGot`).
    void recordPcrelRelocation(const Operand& arg, ptasm::Target target, FieldLayout layout, PcrelTarget where,
                               bool viaGot, Statement& line);
    // A relocation type through the GOT (elf.gotRelocations, plan 0.2:E2.A5).
    [[nodiscard]] bool throughGot(int type) const;
};
