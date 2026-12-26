#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Abi.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/Encoder.h"
#include "ptasm/assembler/Layout.h"
#include "ptasm/assembler/OperandClassifier.h"
#include "ptasm/assembler/SourceMap.h"
#include "ptasm/assembler/SourceStatement.h"
#include "ptasm/assembler/SymbolTable.h"
#include "ptasm/assembler/Syntax.h"

constexpr int kAddressHexDigits = 8; // hex digits to print for a symbol address
constexpr int kBytesPerDumpLine = 8; // how many bytes dumpData() prints before wrapping

// Assembles one source into the caller's Bom: AsmParser (with ANTLR) makes
// the statement list; running it in order places every line and records
// every name (Layout, SymbolTable); then the passes -- lay out the named
// sections, resolve operands (OperandClassifier), encode (Encoder).
class Assembler {
public:
	// `syntax` is resolved by the caller (-s or the source's extension,
	// never machine file): it picks the grammar and whether names fold case.
	// `bom` comes with its Machine already in it (moved there by the
	// caller, its owner); it must outlive this Assembler.
	Assembler(const Cpu& cpu, Bom& bom, Diagnostics& diagnostics, Syntax syntax = Syntax::intel)
		: symbols(syntax != Syntax::att), syntax(syntax), cpu(&cpu), bom(&bom), diagnostics(&diagnostics),
		  classifier(symbols, layout, encoder, syntax) {
		encoder.setCpu(cpu, bom.machine);
		encoder.setDiagnostics(diagnostics);
	}

	// -v/--verbose: the trace of each line, how it was sized and encoded,
	// and the internal dumps, on stdout.
	// --pic: position-independent from the first line, until .option
	// nopic (plan 0.2:E2.A5). Before assemble().
	void setPic(bool value) { pic = value; }
	void setVerbose(bool value) {
		verbose = value;
		encoder.setVerbose(value);
	}
	// --org: wins over every .ORG in the source. Before assemble().
	void overrideOrigin(int64_t org) { layout.overrideAddress(org); }
	// --defsym NAME=value: a constant, as .EQU makes, before assemble().
	// False if the name is already defined (an earlier --defsym).
	bool defineSymbol(const std::string& name, int64_t value);
	// .include (plan 0.2:E2.A7): the source's name, the --include-dir
	// directories, and where to record each line's file and line (shared
	// with the Diagnostics and, for -g, the writer). Before assemble().
	void setIncludes(std::string name, std::vector<std::string> directories, std::shared_ptr<SourceMap> map) {
		sourceName = std::move(name);
		includeDirectories = std::move(directories);
		sourceMap = std::move(map);
	}

	// Parses `sourceText`, runs its statements, then the passes; every
	// problem is reported through the Diagnostics. Once per Assembler.
	void assemble(const std::string& sourceText);

	// Fills the caller's Bom from the sections and symbols (again on each
	// call) and returns it: drops any empty section and finalizes pending
	// section names (a lone bare-.ORG section becomes ".text"; two or more
	// become "ORG_0"/"ORG_1"/...). Every output format is a ObjectWriter
	// operating only on this. See docs/BOM.md.
	const Bom& getBom();

private:
	Layout layout;
	std::vector<std::string> sourceLines;
	std::vector<ListingNote> listingNotes;
	SymbolTable symbols;
	std::set<std::string> commandLineNames; // --defsym's, by SymbolTable::key
	// The line (as assembled) where each label and constant is first
	// defined, by SymbolTable::key: a second definition's note points there.
	std::map<std::string, size_t> definedAt;
	void recordDefinition(const std::string& name, size_t line);
	// "first defined here", after the error about `name`'s second definition.
	void noteFirstDefinition(const std::string& name);
	Syntax syntax;
	bool verbose = false;
	std::string sourceName;
	std::vector<std::string> includeDirectories;
	std::shared_ptr<SourceMap> sourceMap;
	size_t expansionLabels = 0; // labels placed for "becomes" steps (plan 0.2:E3.T1)
	bool pic = false; // what isPic() tests: --pic, then each .option pic/nopic (plan 0.2:E2.A5)
	bool rvc = true; // .option rvc / norvc (plan 0.3:E20.T106)
	std::vector<std::pair<bool, bool>> pushedOptions; // .option push\'s saved pic and rvc, the last on top
	const Cpu* cpu;
	Bom* bom; // owned by the caller; holds the Machine, filled by getBom
	Encoder encoder;
	Diagnostics* diagnostics;
	OperandClassifier classifier;

	// A .ADDR slot's size: machine.description.addressBits, rounded up to a power of
	// two bytes.
	[[nodiscard]] int addressSlotBytes() const;
	// `forced`: parse in this syntax rather than the source's (a
	// pseudo-instruction's expansion is always in Intel order).
	[[nodiscard]] std::vector<SourceStatement> parse(const std::string& sourceText,
	                                                 std::optional<Syntax> forced = std::nullopt) const;
	[[nodiscard]] int64_t evaluate(const std::vector<Term>& terms, size_t line) const;

	// Running the statement list, one kind each.
	bool addStatement(Statement line);
	// A line's form as `pseudo` lists it: without register widths, if so listed.
	[[nodiscard]] ptasm::Form pseudoForm(const Statement& line, const ptasm::Pseudo& pseudo) const;
	// A pseudo-instruction's line: its form matched, an alternative chosen
	// from what pass 1 knows, and its instructions added in its place.
	bool expandPseudo(const Statement& line, const ptasm::Pseudo& pseudo);
	// An operand's value, if pass 1 can compute it: numbers and .EQU
	// constants defined so far.
	[[nodiscard]] std::optional<int64_t> knownValue(const Operand& operand) const;
	// The bits a "when"'s address part keeps of `value` (fitsu(%lo(v), 0)).
	[[nodiscard]] std::optional<int64_t> partValue(const ptasm::Pseudo::Alternative& tested,
	                                               const ptasm::Form& form, int64_t value) const;
	// The first alternative whose "when" holds on what pass 1 knows, or
	// the last, general one.
	[[nodiscard]] const ptasm::Pseudo::Alternative* chooseAlternative(
	    const ptasm::Pseudo& pseudo, const ptasm::Form& form, const std::vector<const Operand*>& byPosition) const;
	void run(const directive::Label& label);
	void run(const directive::Org& org);
	void run(const directive::Equ& equ);
	void run(const directive::Set& set);
	void run(const directive::Global& global);
	void run(const directive::Extern& name);
	void run(const directive::Section& section);
	void run(const directive::Align& align);
	void run(const directive::Space& space);
	void run(const directive::SymbolType& type);
	void run(const directive::SymbolSize& size);
	void run(const directive::Local& local);
	void run(const directive::Weak& weak);
	void run(const directive::Common& common);
	void run(const directive::File& file);
	void run(const directive::Ident& ident);
	void run(const directive::Cfi& cfi);
	void run(const directive::Attribute& attribute);
	void run(const directive::ElfFlag& flag);
	void run(const directive::Pic& option);
	void run(const directive::OptionStack& option);
	void run(const directive::Compression& option);
	// Whether a line's size can change once later lines are in.
	[[nodiscard]] bool variableSizes() const { return encoder.usesWidths() || cpu->isa().compresses(); }
	// Writes an instruction in its compressed form where one fits.
	void compress(Statement& line);
	[[nodiscard]] Instruction numberParts(const Statement& line, std::vector<std::optional<int64_t>>& constants);
	// A jump written compressed keeps the 32-bit instruction it means.
	void keepWide(Instruction& instruction, const ptasm::Pseudo::Step& same) const;
	static std::shared_ptr<const Instruction> widened(const Instruction& instruction, const ptasm::Pseudo::Step& same);
	// .size's, evaluated once the layout is known.
	std::vector<directive::SymbolSize> pendingSizes;
	void markUndefinedExternal();
	bool resolveWidths(Statement& line);
	// A name of a register in a space, where the instruction has a form
	// taking that space at its position, becomes that register: its index
	// (plan 0.2:E1.A5: `l.mfspr r3, r0, SR`).
	void nameSpaceRegisters(Statement& line) const;
	[[nodiscard]] bool takesSpace(const std::string& mnemonic, size_t position, const std::string& space) const;
	bool registersAgree(const Statement& line);
	[[nodiscard]] static bool onlyZeros(const Statement& line);
	[[nodiscard]] std::vector<std::uint8_t> nopPadding(size_t size) const;
	void padTo(int64_t alignment, const directive::Align& align);
	void padFor(const Layout::PaddingRule& rule, int64_t address, Statement& padding) const;
	void relax();
	bool regrow(Statement& line, size_t block, bool first);
	// Deferred values (plan 0.2:E2.A2).
	[[nodiscard]] bool namesLater(const std::vector<Term>& terms) const;
	[[nodiscard]] bool followsLayout(const std::vector<Term>& terms) const;
	void resolveLater();
	void reevaluateLayoutEqus();
	// Formulas (plan 0.2:E2.A1): an .EQU's names, as terms, and its value.
	[[nodiscard]] static std::vector<Term> namesOf(const directive::Equ& equ);
	[[nodiscard]] int64_t valueOf(const directive::Equ& equ, bool report) const;
	struct FormulaValue {
		int64_t value{};
		std::map<size_t, int> labels; // per section, labels added less those subtracted
		bool failed = false;
	};
	[[nodiscard]] FormulaValue formulaValue(const Formula& formula, size_t line, bool report) const;
	[[nodiscard]] FormulaValue applyOperator(const std::string& operation, FormulaValue left,
	                                         const FormulaValue& right, size_t line, bool report) const;
	std::vector<directive::Equ> laterEqus;  // naming something not yet known
	std::vector<directive::Equ> layoutEqus; // following the layout (a label difference)
	std::set<std::string> layoutNames;      // their keys
	bool laterSpace = false;                // a .SPACE sized by the re-layout
	// .cfi_* frames (plan 0.2:E4.T3): each rule at the index of the line it
	// comes before, in its section; turned into offsets by getBom.
	struct PlacedRule {
		size_t index{};
		FrameRule rule;
	};
	struct PlacedFrame {
		size_t block{};
		size_t start{};
		size_t end{};
		size_t line{};
		std::vector<PlacedRule> rules;
		bool failed = false; // its .cfi_startproc was an error: its lines are taken, and it is dropped
	};
	std::optional<PlacedFrame> openFrame;
	std::vector<PlacedFrame> placedFrames;
	std::optional<ptasm::UnwindRules> unwind;
	bool unwindReported = false; // the machine file can't give a CIE: said once
	bool startFrame(const directive::Cfi& cfi);
	[[nodiscard]] std::optional<FrameRule> frameRule(const directive::Cfi& cfi);
	[[nodiscard]] size_t offsetIn(size_t block, size_t index) const;
	void placeFrames(const std::vector<size_t>& newIndex);
	static void run(const directive::Trace& trace);

	// The passes, once every statement has run.
	void runPasses();
	void encodeInstructions();
	void dumpSymbols();
	void dumpLines();
	void dumpData();
	void setSourceText(const std::string& text);
	// Records a constant or a section switch on the current line, for the
	// listing; a section note names the section now current.
	void addListingNote(ListingNote note);
};
