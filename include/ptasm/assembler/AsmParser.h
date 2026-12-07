#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "generated/ptasmBaseVisitor.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/SourceStatement.h"
#include "ptasm/cpu/Machine.h"

constexpr int kHexBase = 16;     // std::strtol base for BYTE/HEX tokens
constexpr int kDecimalBase = 10; // std::strtol base for NUMBER tokens

// Walks the parse tree (either grammar) into a list of statements --
// lines and directives, in file order -- for the Assembler to run. It
// decides nothing about addresses or values; a problem only the parse
// tree shows (too many operands, a bad register name) is reported here.
class AsmParser : public ptasmBaseVisitor {
public:
    struct Settings {
        int maxOperands{};      // bounds an instruction's operand count (Cpu)
        int addressSlotBytes{}; // a .ADDR slot's width
        int wordSlotBytes = 2;  // a .WORD slot's (the machine file's syntaxes.gas.word)
        bool alignPower = false; // .ALIGN takes a power of two (syntaxes.gas.align)
        int dwordSlotBytes = 0;  // a .dword slot's (syntaxes.gas.dword); 0: no .dword
        bool verbose = false;   // the list carries -v's echo of each line (directive::Trace)
        const std::vector<Register>* registers = nullptr; // the machine file's register list
        const std::map<std::string, Elf::Flag>* elfFlags = nullptr; // elf.flags: the directives that set one
    };
    AsmParser(Diagnostics& diagnostics, Settings settings)
        : diagnostics(&diagnostics), maxOperands(settings.maxOperands), addressSlotBytes(settings.addressSlotBytes),
          wordSlotBytes(settings.wordSlotBytes), alignPower(settings.alignPower),
          dwordSlotBytes(settings.dwordSlotBytes), verbose(settings.verbose),
          registers(settings.registers), elfFlags(settings.elfFlags) {}

    // The statements so far, handed over (the parser keeps none). A name
    // GAS's comma form `.equ` defines more than once is .SET's from the
    // first (plan 0.2:E14.T6), as GNU as and llvm-mc read it.
    [[nodiscard]] std::vector<SourceStatement> takeStatements();

private:
    Diagnostics* diagnostics;
    int maxOperands;
    int addressSlotBytes;
    int wordSlotBytes;
    bool alignPower;
    int dwordSlotBytes;
    bool verbose;
    const std::vector<Register>* registers;
    const std::map<std::string, Elf::Flag>* elfFlags;
    std::vector<SourceStatement> statements;
    // Each statement GAS's comma form `.equ name, value` made, by index.
    std::vector<size_t> gasEqus;

    // A register a name stands for: R<n>, PC, or a register-list entry.
    struct RegisterRef {
        std::optional<int> number;     // none for the pc (unless it is a general register)
        std::optional<uint16_t> entry; // its index in the register list
        bool pc = false;
    };
    [[nodiscard]] std::optional<RegisterRef> registerNamed(const std::string& text) const;
    // A register operand for `text` (a name registerNamed knows), or an
    // error at `line` if it can't be one (the pc).
    Operand registerOperand(const std::string& text, const RegisterRef& ref, size_t line);
    // A name a label or directive declares; an error if it's a register's.
    std::string declaredName(ptasmParser::NameContext* ctx, const char* what);
    // An expression's terms as a value; an error for each register in it.
    std::vector<Term> valueTerms(ptasmParser::ExpressionContext* ctx);
    void rejectRegisters(std::vector<Term>& terms, size_t line);
    // A data line of `items`, one slot of `slotBytes` each.
    void addDataSlots(int slotBytes, bool addressSlot, const std::vector<Operand>& items, size_t line);
    enum class Brackets : std::uint8_t { one, two }; // [..] or [[..]]
    struct AddressTerms {
        std::vector<std::pair<RegisterRef, std::string>> registers; // with how each was written
        // An index register with its scale ([rdi + rcx*4]); a second
        // register with none is the index at scale 1.
        std::optional<std::pair<RegisterRef, std::string>> index;
        Term scale{.label = {}, .value = 1};
        std::vector<Term> values;
        std::string part;
        size_t plainTerms = 0; // numbers and labels outside an address part
    };
    void collectAddress(ptasmParser::AddressContext* address, size_t line, AddressTerms& terms);
    void addAddressTerm(ptasmParser::AddressTermContext* term, bool negated, size_t line, AddressTerms& terms);
    std::optional<Operand> indexEntry(ptasmParser::AddressContext* address, size_t line);
    // [..] and [[..]]: the mode from which of the terms are registers.
    Operand memoryOperand(ptasmParser::AddressContext* address, Brackets brackets, size_t line);
    Term termOf(ptasmParser::RegisterTermContext* registerTerm, ptasmParser::NameContext* name,
                ptasmParser::NumberContext* number);

    static std::string toUpper(std::string text);

    // Whether ctx's own operator token (not a nested rule's) is '-'.
    static bool hasMinusOperator(antlr4::ParserRuleContext* ctx);
    // An expression as terms: a sum of names and numbers stays terms; any
    // other part is a formula, a constant defined just before this line
    // (plan 0.2:E2.A1).
    void collectTerms(ptasmParser::ExpressionContext* ctx, bool negated, std::vector<Term>& terms);
    Formula formulaOf(ptasmParser::ExpressionContext* ctx);
    std::string defineFormula(ptasmParser::ExpressionContext* ctx);
    std::string defineFormula(Formula formula, size_t line);
    Formula formulaOf(ptasmParser::AddressFormulaContext* ctx);
    Formula leafFormula(const Term& term, size_t line);
    void addScaledTerm(ptasmParser::ScaledTermContext* scaled, bool negated, size_t line, AddressTerms& terms);
    static std::string operatorOf(antlr4::ParserRuleContext* ctx);
    static bool isHere(ptasmParser::ExpressionContext* ctx);
    static bool isHereAlias(const std::vector<Term>& terms);
    std::string hereLabel(ptasmParser::ExpressionContext* ctx);
    [[nodiscard]] std::optional<std::string> elfFlagFor(const std::string& name) const;
    std::string numberedLabel(const std::string& number);
    std::string labelReference(antlr4::tree::TerminalNode* reference);
    size_t formulas = 0;
    // Each numbered label's definitions so far (plan 0.2:E3.T1): the k-th
    // "1:" is the label ".L1@k", which no source can name.
    std::map<std::string, size_t> numberedLabels;
    // Each written formula's constant, by its parse node: a node visited
    // twice defines one.
    std::map<const antlr4::ParserRuleContext*, std::string> formulaByNode;

    // Strips the surrounding quotes from a matched STRING token's raw text
    // and decodes GAS's backslash escapes in what's left: \n \t \r \b \f
    // \v \a \" \\, \NNN (octal, 1-3 digits) and \xHH.
    static std::vector<std::uint8_t> decodeStringLiteral(const std::string& rawMatchedText);
    bool addConstantBytes(const std::vector<Operand>& items, size_t line);


    // One per directive visitDirective handles.
    void handleOrg(ptasmParser::DirectiveContext* ctx);
    void handleEqu(ptasmParser::DirectiveContext* ctx);
    void handleSet(ptasmParser::DirectiveContext* ctx);
    void handleGlobal(ptasmParser::DirectiveContext* ctx);
    void handleAlign(ptasmParser::DirectiveContext* ctx);
    void handleExtern(ptasmParser::DirectiveContext* ctx);
    void handleSection(ptasmParser::DirectiveContext* ctx);
    void handleSpace(ptasmParser::DataDirectiveContext* ctx);

    // GAS's directives by their dotted name (plan 0.2:E2.T1),
    // GasDirectives.cpp. Each argument as written: a string, an @type, a
    // %register, or a value.
    struct DirectiveArg {
        enum class Kind : std::uint8_t { text, type, reg, value };
        Kind kind = Kind::value;
        std::string text;        // a string's bytes, a type's or register's name
        std::vector<Term> terms; // a value's
    };
    std::vector<DirectiveArg> directiveArgs(ptasmParser::DirectiveArgsContext* ctx);
    void handleDotted(ptasmParser::DottedDirectiveContext* ctx);
    bool runGasDirective(const std::string& name, const std::vector<DirectiveArg>& args, size_t line);
    void gasAlign(const std::string& name, const std::vector<DirectiveArg>& args, size_t line);
    void gasDword(const std::vector<DirectiveArg>& args, size_t line);
    void gasType(const std::vector<DirectiveArg>& args, size_t line);
    void gasSize(const std::vector<DirectiveArg>& args, size_t line);
    void gasBinding(const std::string& directiveName, const std::vector<DirectiveArg>& args, size_t line);
    void gasCommon(const std::vector<DirectiveArg>& args, size_t line);
    void gasFileOrIdent(const std::string& name, const std::vector<DirectiveArg>& args, size_t line);
    void gasSyntax(const std::string& name, const std::vector<DirectiveArg>& args, size_t line);
    void gasCfi(const std::string& name, const std::vector<DirectiveArg>& args, size_t line);
    void gasCfiSections(const std::vector<DirectiveArg>& args, size_t line);
    void gasAttribute(const std::vector<DirectiveArg>& args, size_t line);
    void gasOption(const std::vector<DirectiveArg>& args, size_t line);
    // A .cfi_* register: a name (%rbp, ra, R1) or a DWARF number.
    bool cfiRegister(const DirectiveArg& arg, size_t line, directive::Cfi& cfi);
    void sectionAttributes(ptasmParser::DirectiveArgsContext* ctx, directive::Section& section);
    // The name an argument is, when it is one name; else an error.
    std::optional<std::string> argName(const DirectiveArg& arg, size_t line, const char* what);
    bool att = false; // the file is read as AT&T (attProg)

public:
    std::any visitIntelProg(ptasmParser::IntelProgContext* ctx) override;
    std::any visitIntelLine(ptasmParser::IntelLineContext* ctx) override;
    std::any visitInstruction(ptasmParser::InstructionContext* ctx) override;
    std::any visitDirective(ptasmParser::DirectiveContext* ctx) override;
    std::any visitLabel(ptasmParser::LabelContext* ctx) override;
    std::any visitOperandList(ptasmParser::OperandListContext* ctx) override;
    std::any visitOperand(ptasmParser::OperandContext* ctx) override;
    Operand baseMemoryOperand(ptasmParser::BaseMemoryContext* ctx, size_t line);
    std::any visitRegisterTerm(ptasmParser::RegisterTermContext* ctx) override;
    std::any visitExpression(ptasmParser::ExpressionContext* ctx) override;
    std::any visitValue(ptasmParser::ValueContext* ctx) override;
    std::any visitAddressPart(ptasmParser::AddressPartContext* ctx) override;
    std::any visitSuffixPart(ptasmParser::SuffixPartContext* ctx) override;
    std::any visitNameSuffix(ptasmParser::NameSuffixContext* ctx) override;
    std::any visitString_(ptasmParser::String_Context* ctx) override;
    std::any visitName(ptasmParser::NameContext* ctx) override;
    std::any visitNumber(ptasmParser::NumberContext* ctx) override;
    std::any visitMnemonic(ptasmParser::MnemonicContext* ctx) override;
    std::any visitDataDirective(ptasmParser::DataDirectiveContext* ctx) override;

    // AT&T semantic actions. visitAttOperand/
    // visitAttScaledIndex return std::vector<Operand> (size 1, or 2 for
    // a scaled-index operand), not a bare Operand -- every other
    // ArgType-producing visit method here still returns one Operand
    // directly; see visitAttOperand's own comment for why this one
    // family needs the uniform-vector shape instead.
    std::any visitAttProg(ptasmParser::AttProgContext* ctx) override;
    std::any visitAttLine(ptasmParser::AttLineContext* ctx) override;
    std::any visitAttInstruction(ptasmParser::AttInstructionContext* ctx) override;
    std::any visitAttOperandList(ptasmParser::AttOperandListContext* ctx) override;
    std::any visitAttOperand(ptasmParser::AttOperandContext* ctx) override;
    std::any visitAttRegister(ptasmParser::AttRegisterContext* ctx) override;
    std::any visitAttImmediate(ptasmParser::AttImmediateContext* ctx) override;
    std::any visitAttRegisterIndirect(ptasmParser::AttRegisterIndirectContext* ctx) override;
    std::any visitAttDisplacement(ptasmParser::AttDisplacementContext* ctx) override;
    std::any visitAttIndexed(ptasmParser::AttIndexedContext* ctx) override;
    std::any visitAttReg(ptasmParser::AttRegContext* ctx) override;
    std::any visitAttScaledIndex(ptasmParser::AttScaledIndexContext* ctx) override;
    std::any visitAttIndirectTarget(ptasmParser::AttIndirectTargetContext* ctx) override;
};
