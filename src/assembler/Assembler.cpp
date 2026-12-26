#include "ptasm/assembler/Assembler.h"
#include "ptasm/assembler/SourceMap.h"
#include "ptasm/cpu/Abi.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/assembler/AsmParser.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/SourceStatement.h"
#include "ptasm/assembler/Syntax.h"
#include "ptasm/assembler/SyntaxErrorListener.h"

#include <antlr4-runtime.h>

#include "generated/ptasmLexer.h"
#include "generated/ptasmParser.h"
#include "ptasm/assembler/Encoder.h"
#include "ptasm/cpu/Machine.h"

#include <bitset>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <variant>
#include <utility>
#include <vector>

namespace {

// Where the source first stops being well-formed UTF-8 (the Unicode
// standard's Table 3-7: no overlong forms, surrogates or code points past
// U+10FFFF), which ANTLR's input stream would reject without saying where.
struct Utf8Problem {
    size_t line = 1;
    size_t column = 1; // in characters, as ANTLR counts them
    unsigned char byte = 0;
};

constexpr unsigned char kAsciiEnd = 0x80;
constexpr unsigned char kContinuationLow = 0x80;
constexpr unsigned char kContinuationHigh = 0xBF;

// A character's length from its lead byte (0: no character starts so) and
// the range its second byte must fall in.
struct Utf8Lead {
    size_t length = 0;
    unsigned char low = kContinuationLow;
    unsigned char high = kContinuationHigh;
};

Utf8Lead utf8Lead(unsigned char lead) {
    constexpr unsigned char kTwoFirst = 0xC2;
    constexpr unsigned char kTwoLast = 0xDF;
    constexpr unsigned char kThreeFirst = 0xE0;
    constexpr unsigned char kSurrogateLead = 0xED;
    constexpr unsigned char kThreeLast = 0xEF;
    constexpr unsigned char kFourFirst = 0xF0;
    constexpr unsigned char kFourLast = 0xF4;
    constexpr unsigned char kNotOverlong3 = 0xA0;   // after 0xE0
    constexpr unsigned char kBelowSurrogate = 0x9F; // after 0xED
    constexpr unsigned char kNotOverlong4 = 0x90;   // after 0xF0
    constexpr unsigned char kUpToMax = 0x8F;        // after 0xF4: U+10FFFF
    if (lead < kAsciiEnd) {
        return {.length = 1};
    }
    if (lead >= kTwoFirst && lead <= kTwoLast) {
        return {.length = 2};
    }
    if (lead >= kThreeFirst && lead <= kThreeLast) {
        return {.length = 3,
                .low = lead == kThreeFirst ? kNotOverlong3 : kContinuationLow,
                .high = lead == kSurrogateLead ? kBelowSurrogate : kContinuationHigh};
    }
    if (lead >= kFourFirst && lead <= kFourLast) {
        return {.length = 4,
                .low = lead == kFourFirst ? kNotOverlong4 : kContinuationLow,
                .high = lead == kFourLast ? kUpToMax : kContinuationHigh};
    }
    return {};
}

// Whether the character at `index`, of `lead`'s shape, is complete and well formed.
bool wellFormed(const std::string& text, size_t index, const Utf8Lead& lead) {
    if (lead.length == 0 || index + lead.length > text.size()) {
        return false;
    }
    for (size_t next = 1; next < lead.length; ++next) {
        auto const byte = static_cast<unsigned char>(text[index + next]);
        unsigned char const low = next == 1 ? lead.low : kContinuationLow;
        unsigned char const high = next == 1 ? lead.high : kContinuationHigh;
        if (byte < low || byte > high) {
            return false;
        }
    }
    return true;
}

std::optional<Utf8Problem> firstUtf8Problem(const std::string& text) {
    Utf8Problem problem;
    size_t index = 0;
    while (index < text.size()) {
        auto const lead = static_cast<unsigned char>(text[index]);
        Utf8Lead const shape = utf8Lead(lead);
        if (!wellFormed(text, index, shape)) {
            problem.byte = lead;
            return problem;
        }
        if (lead == '\n') {
            ++problem.line;
            problem.column = 1;
        } else {
            ++problem.column;
        }
        index += shape.length;
    }
    return std::nullopt;
}

// One operand of a --verbose statement dump.
void dumpOperand(const Operand& arg) {
    std::cout << arg.label << " ";
    std::cout << static_cast<int>(arg.type) << " ";
    std::cout << arg.value << " ";
    std::cout << "[";
    for (Term const& immediate : arg.terms) {
        if (!immediate.label.empty()) {
            std::cout << immediate.label << ", ";
        } else {
            std::cout << immediate.value << ", ";
        }
    }
    std::cout << "] ";
}

// GCC's -g line directives, `.file N "name"` and `.loc`, which ptasm doesn't
// read (plan 0.2:E14.T6): each line holding one is reported and blanked, so
// the parser, which has no rule for them, doesn't report it in its own words.
std::string withoutLineDirectives(const std::string& text, Diagnostics& diagnostics) {
    static const std::regex kDirective(R"(^\s*(?:[\w.$]+:\s*)?\.(?:file\s+[0-9]|loc\b|loc_mark_labels\b))",
                                       std::regex::icase);
    if (text.find(".file") == std::string::npos && text.find(".loc") == std::string::npos &&
        text.find(".FILE") == std::string::npos && text.find(".LOC") == std::string::npos) {
        return text;
    }
    std::string result;
    size_t line = 1;
    size_t start = 0;
    while (start <= text.size()) {
        size_t const end = text.find('\n', start);
        std::string const content = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (std::regex_search(content, kDirective)) {
            diagnostics.error(line, "GCC's -g line directives (.file N, .loc) aren't read; assemble the compiler's "
                                    "output without -g");
        } else {
            result += content;
        }
        if (end == std::string::npos) {
            break;
        }
        result += '\n';
        start = end + 1;
        ++line;
    }
    return result;
}

} // namespace

std::vector<SourceStatement> Assembler::parse(const std::string& sourceText, std::optional<Syntax> forced) const {
    std::string const text = withoutLineDirectives(sourceText, *diagnostics);
    if (std::optional<Utf8Problem> const problem = firstUtf8Problem(text)) {
        std::ostringstream message;
        message << "byte 0x" << std::hex << std::uppercase << static_cast<unsigned>(problem->byte)
                << " isn't valid UTF-8; source is read as UTF-8";
        diagnostics->syntaxError(problem->line, problem->column, message.str());
        return {};
    }
    std::optional<antlr4::ANTLRInputStream> stream;
    try {
        stream.emplace(text);
    } catch (const antlr4::IllegalArgumentException& error) {
        diagnostics->syntaxError(0, 0, std::string("the source can't be read: ") + error.what());
        return {};
    }
    antlr4::ANTLRInputStream& input = *stream;
    ptasmLexer lexer(&input);
    antlr4::CommonTokenStream tokens(&lexer);
    SyntaxErrorListener syntaxErrors(*diagnostics);
    lexer.removeErrorListeners();
    lexer.addErrorListener(&syntaxErrors);
    tokens.fill(); // once: both attempts below read these tokens, so a lexer error is reported once
    ptasmParser parser(&tokens);
    bool const att = forced.value_or(syntax) == Syntax::att;
    auto const program = [&]() -> antlr4::ParserRuleContext* {
        return att ? static_cast<antlr4::ParserRuleContext*>(parser.attProg())
                   : static_cast<antlr4::ParserRuleContext*>(parser.intelProg());
    };
    // ANTLR's two-stage parse (plan 0.2:E2.A8): the fast SLL prediction,
    // stopping at the first error; only then the full LL one, with errors
    // reported and recovered from as usual. A source SLL accepts parses
    // the same either way.
    parser.removeErrorListeners();
    parser.setErrorHandler(std::make_shared<antlr4::BailErrorStrategy>());
    parser.getInterpreter<antlr4::atn::ParserATNSimulator>()->setPredictionMode(antlr4::atn::PredictionMode::SLL);
    antlr4::ParserRuleContext* tree = nullptr;
    try {
        tree = program();
    } catch (const antlr4::ParseCancellationException&) {
        tokens.seek(0);
        parser.reset();
        parser.addErrorListener(&syntaxErrors);
        parser.setErrorHandler(std::make_shared<antlr4::DefaultErrorStrategy>());
        parser.getInterpreter<antlr4::atn::ParserATNSimulator>()->setPredictionMode(antlr4::atn::PredictionMode::LL);
        tree = program();
    }
    AsmParser asmParser(*diagnostics, {.maxOperands = cpu->maxOperands(),
                                       .addressSlotBytes = addressSlotBytes(),
                                       .wordSlotBytes = bom->machine.syntaxes.gasWord / static_cast<int>(kBitsPerByte),
                                       .alignPower = bom->machine.syntaxes.gasAlignPower,
                                       .dwordSlotBytes = bom->machine.syntaxes.gasDword / static_cast<int>(kBitsPerByte),
                                       .verbose = verbose,
                                       .registers = &bom->machine.registers,
                                       .elfFlags = bom->machine.elf ? &bom->machine.elf->flags : nullptr});
    if (att) {
        asmParser.visitAttProg(dynamic_cast<ptasmParser::AttProgContext*>(tree));
    } else {
        asmParser.visitIntelProg(dynamic_cast<ptasmParser::IntelProgContext*>(tree));
    }
    return asmParser.takeStatements();
}

bool Assembler::defineSymbol(const std::string& name, int64_t value) {
    if (!symbols.addConstant(name, value)) {
        return false;
    }
    commandLineNames.insert(symbols.key(name));
    return true;
}

void Assembler::assemble(const std::string& sourceText) {
    std::string text = sourceText;
    if (sourceMap) {
        text = expandIncludes(sourceText, sourceName, includeDirectories, *sourceMap, *diagnostics);
        diagnostics->setSourceMap(sourceMap);
    }
    setSourceText(text);
    for (const SourceStatement& statement : parse(text)) {
        std::visit(
            [this](const auto& kind) {
                if constexpr (std::is_same_v<std::decay_t<decltype(kind)>, Statement>) {
                    addStatement(kind);
                } else {
                    run(kind);
                }
            },
            statement);
    }
    runPasses();
}

int64_t Assembler::evaluate(const std::vector<Term>& terms, size_t line) const {
    return symbols.evaluate(terms, line, nullptr, *diagnostics);
}

// Every bare .ORG opens a new section -- or marks an empty current one
// address-preferred -- even when --org has locked the address: the source
// still asked for a new section here.
void Assembler::run(const directive::Org& org) {
    layout.openOrgSection();
    if (verbose) {
        std::cout << "ORG set to: ";
        for (const Term& term : org.terms) {
            if (term.label.empty()) {
                std::cout << term.value << " + ";
            } else {
                std::cout << term.label << " + ";
            }
        }
        std::cout << '\n';
    }
    layout.setAddress(evaluate(org.terms, org.line));
    addListingNote({.lineNumber = org.line, .kind = ListingNote::Kind::section});
}

// Evaluated now, so a name in it must be defined earlier in the file.
// A name the terms use that isn't defined yet, or whose value isn't known
// yet (a deferred .EQU, plan 0.2:E2.A2).
bool Assembler::namesLater(const std::vector<Term>& terms) const {
    return std::ranges::any_of(terms, [&](const Term& term) {
        return !term.label.empty() && (!symbols.isKnown(term.label) || symbols.isDeferred(term.label));
    });
}

// Whether the terms' value changes with the layout: a label, or a
// constant that does.
bool Assembler::followsLayout(const std::vector<Term>& terms) const {
    return std::ranges::any_of(terms, [&](const Term& term) {
        return !term.label.empty() &&
               (symbols.sectionOf(term.label).has_value() || layoutNames.contains(symbols.key(term.label)));
    });
}

void Assembler::run(const directive::Equ& equ) {
    // A name defined later, as GNU as and llvm-mc allow (plan 0.2:E2.A2):
    // a constant now, its value worked out once its names are known.
    if (!equ.name.empty() && namesLater(namesOf(equ)) && !commandLineNames.contains(symbols.key(equ.name))) {
        if (!symbols.addConstant(equ.name, 0)) {
            diagnostics->error(equ.line, "'" + equ.name + "' is already defined; .EQU does not allow redefinition");
            noteFirstDefinition(equ.name);
            return;
        }
        recordDefinition(equ.name, equ.line);
        symbols.markDeferred(equ.name);
        laterEqus.push_back(equ);
        return;
    }
    int64_t const value = valueOf(equ, true);
    if (!equ.name.empty()) {
        if (commandLineNames.contains(symbols.key(equ.name))) {
            diagnostics->error(equ.line, "'" + equ.name + "' is already defined by --defsym");
        } else if (!symbols.addConstant(equ.name, value)) {
            diagnostics->error(equ.line, symbols.isRedefinable(equ.name)
                                             ? "'" + equ.name + "' is already a .SET constant; a name can't be both"
                                             : "'" + equ.name + "' is already defined; .EQU does not allow redefinition");
            noteFirstDefinition(equ.name);
        } else {
            recordDefinition(equ.name, equ.line);
            if (!equ.formula) {
                addListingNote({.lineNumber = equ.line, .kind = ListingNote::Kind::equ, .name = equ.name, .value = value});
            }
            if (followsLayout(namesOf(equ))) { // end - start: again whenever the layout moves
                layoutEqus.push_back(equ);
                layoutNames.insert(symbols.key(equ.name));
            }
        }
    }
    if (verbose && !equ.formula) {
        std::cout << "EQU set: " << equ.name << " to " << value << '\n';
    }
}

// The deferred .EQUs, in rounds until none can be worked out; what is left
// names something never defined (or itself).
void Assembler::resolveLater() {
    for (bool progress = true; progress && !laterEqus.empty();) {
        progress = false;
        for (auto equ = laterEqus.begin(); equ != laterEqus.end();) {
            if (namesLater(namesOf(*equ))) {
                ++equ;
                continue;
            }
            int64_t const value = valueOf(*equ, true);
            symbols.setDeferred(equ->name, value);
            if (!equ->formula) {
                addListingNote({.lineNumber = equ->line, .kind = ListingNote::Kind::equ, .name = equ->name, .value = value});
            }
            if (followsLayout(namesOf(*equ))) {
                layoutEqus.push_back(*equ);
                layoutNames.insert(symbols.key(equ->name));
            }
            equ = laterEqus.erase(equ);
            progress = true;
        }
    }
    for (const directive::Equ& equ : laterEqus) {
        std::vector<Term> const names = namesOf(equ);
        bool const undefined = std::ranges::any_of(names, [&](const Term& term) {
            return !term.label.empty() && !symbols.isKnown(term.label);
        });
        if (undefined) {
            static_cast<void>(evaluate(names, equ.line)); // reports the undefined name, as before
        } else if (equ.formula) {
            diagnostics->error(equ.line, "a formula here can't be worked out: it depends on itself");
        } else {
            diagnostics->error(equ.line, "'" + equ.name + "' can't be worked out: it depends on itself");
        }
    }
    laterEqus.clear();
}

namespace {

// Each operator on two values, already checked (a unary one takes `right`).
struct Operands {
    int64_t left{};
    int64_t right{};
};

int64_t truth(bool value) { return value ? -1 : 0; }
int64_t wrapped(uint64_t value) { return static_cast<int64_t>(value); }
uint64_t bitsOf(int64_t value) { return static_cast<uint64_t>(value); }

const std::map<std::string, int64_t (*)(Operands)>& operations() {
    static const std::map<std::string, int64_t (*)(Operands)> kOperations = {
        {"+", [](Operands values) { return wrapped(bitsOf(values.left) + bitsOf(values.right)); }},
        {"-", [](Operands values) { return wrapped(bitsOf(values.left) - bitsOf(values.right)); }},
        {"*", [](Operands values) { return wrapped(bitsOf(values.left) * bitsOf(values.right)); }},
        // INT64_MIN / -1 wraps, as the hardware's would.
        {"/", [](Operands values) { return values.right == -1 ? wrapped(0 - bitsOf(values.left)) : values.left / values.right; }},
        {"%", [](Operands values) { return values.right == -1 ? int64_t{0} : values.left % values.right; }},
        {"<<", [](Operands values) { return wrapped(bitsOf(values.left) << bitsOf(values.right)); }},
        {">>", [](Operands values) { return wrapped(bitsOf(values.left) >> bitsOf(values.right)); }},
        {"|", [](Operands values) { return wrapped(bitsOf(values.left) | bitsOf(values.right)); }},
        {"&", [](Operands values) { return wrapped(bitsOf(values.left) & bitsOf(values.right)); }},
        {"^", [](Operands values) { return wrapped(bitsOf(values.left) ^ bitsOf(values.right)); }},
        {"!", [](Operands values) { return wrapped(bitsOf(values.left) | ~bitsOf(values.right)); }},
        {"==", [](Operands values) { return truth(values.left == values.right); }},
        {"!=", [](Operands values) { return truth(values.left != values.right); }},
        {"<>", [](Operands values) { return truth(values.left != values.right); }},
        {"<", [](Operands values) { return truth(values.left < values.right); }},
        {">", [](Operands values) { return truth(values.left > values.right); }},
        {"<=", [](Operands values) { return truth(values.left <= values.right); }},
        {">=", [](Operands values) { return truth(values.left >= values.right); }},
        {"&&", [](Operands values) { return int64_t{values.left != 0 && values.right != 0 ? 1 : 0}; }},
        {"||", [](Operands values) { return int64_t{values.left != 0 || values.right != 0 ? 1 : 0}; }},
        {"u-", [](Operands values) { return wrapped(0 - bitsOf(values.right)); }},
        {"u+", [](Operands values) { return values.right; }},
        {"u~", [](Operands values) { return wrapped(~bitsOf(values.right)); }},
        {"u!", [](Operands values) { return int64_t{values.right == 0 ? 1 : 0}; }},
    };
    return kOperations;
}

std::optional<int64_t> applyPlain(const std::string& operation, Operands values) {
    auto const found = operations().find(operation);
    return found == operations().end() ? std::nullopt : std::optional<int64_t>(found->second(values));
}

} // namespace

std::vector<Term> Assembler::namesOf(const directive::Equ& equ) {
    if (!equ.formula) {
        return equ.terms;
    }
    std::vector<Term> names;
    std::vector<const Formula*> pending{equ.formula.get()};
    while (!pending.empty()) {
        const Formula* formula = pending.back();
        pending.pop_back();
        if (!formula->name.empty()) {
            names.push_back(Term{.label = formula->name});
        }
        for (const Formula& operand : formula->operands) {
            pending.push_back(&operand);
        }
    }
    return names;
}

// `report`: say what is wrong; false when the layout moved and the
// formula was already worked out once.
int64_t Assembler::valueOf(const directive::Equ& equ, bool report) const {
    if (!equ.formula) {
        return evaluate(equ.terms, equ.line);
    }
    FormulaValue const result = formulaValue(*equ.formula, equ.line, report);
    bool const address = std::ranges::any_of(result.labels, [](const auto& count) { return count.second != 0; });
    if (address && !result.failed && report) {
        diagnostics->error(equ.line, "a formula is a constant: its labels must cancel (end - start), as GNU as and "
                                     "llvm-mc require");
    }
    return result.value;
}

// NOLINTNEXTLINE(misc-no-recursion): a formula's operands nest.
Assembler::FormulaValue Assembler::formulaValue(const Formula& formula, size_t line, bool report) const {
    if (formula.op.empty()) {
        FormulaValue leaf{.value = formula.value};
        if (!formula.name.empty()) {
            leaf.value = evaluate({Term{.label = formula.name}}, line);
            if (std::optional<size_t> const section = symbols.sectionOf(formula.name)) {
                leaf.labels[*section] = 1;
            }
        }
        return leaf;
    }
    FormulaValue left = formulaValue(formula.operands.front(), line, report);
    if (formula.operands.size() == 1) {
        return applyOperator(formula.op, FormulaValue{}, left, line, report);
    }
    FormulaValue const right = formulaValue(formula.operands[1], line, report);
    return applyOperator(formula.op, std::move(left), right, line, report);
}

// GNU as's operators, as GNU as and llvm-mc both work them out: 64 bits,
// wrapping; >> logical; a comparison true as -1, && || ! as 1; division by
// zero an error, as llvm-mc makes it (GNU as gives 1).
Assembler::FormulaValue Assembler::applyOperator(const std::string& operation, FormulaValue left,
                                                 const FormulaValue& right, size_t line, bool report) const {
    auto const fail = [&](const std::string& message) {
        if (report) {
            diagnostics->error(line, message);
        }
        return FormulaValue{.failed = true};
    };
    if (left.failed || right.failed) {
        return FormulaValue{.failed = true};
    }
    if (operation == "+" || operation == "-") {
        for (const auto& [section, count] : right.labels) {
            left.labels[section] += operation == "+" ? count : -count;
        }
        left.value = applyPlain(operation, {.left = left.value, .right = right.value}).value_or(0);
        return left;
    }
    auto const hasLabels = [](const FormulaValue& value) {
        return std::ranges::any_of(value.labels, [](const auto& count) { return count.second != 0; });
    };
    if (hasLabels(left) || hasLabels(right)) {
        return fail("a label in a formula must be in a difference (end - start), as GNU as and llvm-mc take it");
    }
    if ((operation == "/" || operation == "%") && right.value == 0) {
        return fail("division by zero in a formula");
    }
    constexpr int64_t kWidth = 64;
    if ((operation == "<<" || operation == ">>") && (right.value < 0 || right.value >= kWidth)) {
        return fail("a shift by " + std::to_string(right.value) + " in a formula: 0 to 63");
    }
    std::optional<int64_t> const value = applyPlain(operation, {.left = left.value, .right = right.value});
    if (!value) {
        return fail("'" + operation + "' isn't an operator ptasm knows");
    }
    return FormulaValue{.value = *value};
}

// Each .EQU that follows the layout, from the labels as they are now.
void Assembler::reevaluateLayoutEqus() {
    for (const directive::Equ& equ : layoutEqus) {
        symbols.setDeferred(equ.name, valueOf(equ, false));
    }
}

void Assembler::run(const directive::Set& set) {
    int64_t const value = evaluate(set.terms, set.line);
    if (commandLineNames.contains(symbols.key(set.name))) {
        diagnostics->error(set.line, "'" + set.name + "' is already defined by --defsym");
    } else if (!symbols.addRedefinable(set.name, value, set.line)) {
        diagnostics->error(set.line, "'" + set.name + "' is already defined as a label or .EQU constant; "
                                                      "a name can't also be a .SET constant");
        noteFirstDefinition(set.name);
    } else {
        recordDefinition(set.name, set.line);
        addListingNote({.lineNumber = set.line, .kind = ListingNote::Kind::set, .name = set.name, .value = value});
    }
    if (verbose) {
        std::cout << "SET: " << set.name << " to " << value << '\n';
    }
}

void Assembler::run(const directive::Global& global) {
    symbols.markGlobal(global.name);
    if (verbose) {
        std::cout << "GLOBAL: " << global.name << '\n';
    }
}

void Assembler::run(const directive::Extern& name) {
    symbols.markExtern(name.name);
    if (verbose) {
        std::cout << "EXTERN: " << name.name << '\n';
    }
}

void Assembler::run(const directive::Section& section) {
    layout.openSection(section.name);
    if (section.flags) {
        Section& opened = layout.current();
        opened.flags = section.flags;
        opened.type = section.type;
        opened.entsize = section.entsize.empty() ? 0 : evaluate(section.entsize, section.line);
    }
    addListingNote({.lineNumber = section.line, .kind = ListingNote::Kind::section, .name = section.name});
    if (verbose) {
        std::cout << "SECTION: " << section.name << '\n';
    }
}

// Padding up to the next multiple: zeros, as a reserved-bytes line, or
// the fill byte.
void Assembler::run(const directive::Align& align) {
    int64_t const value = evaluate(align.terms, align.line);
    constexpr int64_t kWidestPower = 62;
    if (align.power ? (value < 0 || value > kWidestPower) : value <= 0) {
        diagnostics->error(align.line, align.power ? ".P2ALIGN needs a power of two from 0 to 62, got " +
                                                         std::to_string(value)
                                                   : ".ALIGN needs a positive value, got " + std::to_string(value));
        return;
    }
    padTo(align.power ? int64_t{1} << value : value, align);
}

void Assembler::padTo(int64_t alignment, const directive::Align& align) {
    layout.noteAlignment(alignment);
    const Section& current = layout.current();
    bool const code = current.flags ? current.flags->find('x') != std::string::npos
                                    : isCodeSectionName(current.sectionName);
    Layout::PaddingRule rule{.alignment = alignment, .line = align.line};
    if (!align.most.empty()) {
        rule.most = evaluate(align.most, align.line);
    }
    if (!align.fill.empty() && evaluate(align.fill, align.line) != 0) {
        rule.fill = static_cast<std::uint8_t>(evaluate(align.fill, align.line));
    }
    rule.compressed = rvc;
    rule.nops = align.fill.empty() && code && !bom->machine.nops.empty();
    Statement padding{.kind = Reserve{}, .lineNumber = align.line};
    padFor(rule, layout.address(), padding);
    if (verbose) {
        std::cout << "ALIGN: padding " << padding.size << " byte(s) to reach a multiple of " << alignment << '\n';
    }
    // With relaxation (a machine file naming widths, plan 0.2:E3.T2, or
    // after a .SPACE sized later), the padding is kept, even empty, to be
    // recomputed as lines move.
    bool const relaxing = variableSizes() || laterSpace;
    if (padding.size == 0 && !relaxing) {
        return;
    }
    if (relaxing) {
        layout.notePadding(rule);
    }
    addStatement(std::move(padding));
}

// Padding at `address` by `rule`: its size, and its bytes -- NOPs in code,
// the fill byte, or reserved zeros.
void Assembler::padFor(const Layout::PaddingRule& rule, int64_t address, Statement& padding) const {
    if (rule.space) { // a deferred .SPACE: its size from the names as they are now
        int64_t const count = symbols.evaluate(*rule.space, rule.line, nullptr, *diagnostics);
        padding.size = static_cast<size_t>(std::max<int64_t>(count, 0));
        if (rule.fill) {
            padding.kind = Bytes{};
            padding.bytes.assign(padding.size, *rule.fill);
        } else {
            padding.kind = Reserve{};
            padding.bytes.assign(padding.size, 0x00);
        }
        return;
    }
    int64_t size = (rule.alignment - (address % rule.alignment)) % rule.alignment;
    if (rule.most && size > *rule.most) {
        size = 0; // GAS's third argument: skip padding longer than that
    }
    padding.size = static_cast<size_t>(size);
    if (rule.nops && size > 0) {
        padding.kind = Bytes{};
        padding.bytes = nopPadding(padding.size);
        if (cpu->isa().compresses()) {
            // As llvm-mc: the part short of a whole NOP comes first, and
            // under norvc it is zeros.
            size_t const rest = padding.size % bom->machine.nops.size();
            std::vector<std::uint8_t> bytes = rest > 0 ? nopPadding(rest) : std::vector<std::uint8_t>{};
            if (!rule.compressed) {
                std::ranges::fill(bytes, std::uint8_t{0});
            }
            std::vector<std::uint8_t> const whole = nopPadding(padding.size - rest);
            bytes.insert(bytes.end(), whole.begin(), whole.end());
            padding.bytes = std::move(bytes);
        }
    } else if (rule.fill) {
        padding.kind = Bytes{};
        padding.bytes.assign(padding.size, *rule.fill);
    } else {
        padding.kind = Reserve{};
        padding.bytes.assign(padding.size, 0x00);
    }
}

// `size` bytes of NOPs: the longest the machine file has that fits, then
// the rest, as llvm-mc pads (plan 0.2:E2.A3).
std::vector<std::uint8_t> Assembler::nopPadding(size_t size) const {
    std::vector<std::uint8_t> bytes;
    const std::vector<std::vector<std::uint8_t>>& nops = bom->machine.nops;
    while (bytes.size() < size) {
        const std::vector<std::uint8_t>& nop = nops[std::min(size - bytes.size(), nops.size()) - 1];
        bytes.insert(bytes.end(), nop.begin(), nop.end());
    }
    return bytes;
}

void Assembler::run(const directive::SymbolType& type) {
    symbols.setType(type.name, type.type);
}

void Assembler::run(const directive::SymbolSize& size) {
    pendingSizes.push_back(size);
}

void Assembler::run(const directive::Local& local) {
    if (symbols.isWeak(local.name)) {
        diagnostics->error(local.line, "'" + local.name + "' can't be both .weak and .local");
        return;
    }
    symbols.markLocal(local.name);
}

void Assembler::run(const directive::Weak& weak) {
    if (symbols.isLocal(weak.name)) {
        diagnostics->error(weak.line, "'" + weak.name + "' can't be both .weak and .local");
        return;
    }
    symbols.markWeak(weak.name);
    if (verbose) {
        std::cout << "WEAK: " << weak.name << '\n';
    }
}

// A .LOCAL common symbol is allocated here, in .bss, as GAS and llvm-mc
// do; any other is left to the linker.
void Assembler::run(const directive::Common& common) {
    int64_t const size = evaluate(common.size, common.line);
    int64_t const align = common.align.empty() ? 1 : evaluate(common.align, common.line);
    if (size < 0 || align <= 0) {
        diagnostics->error(common.line, ".comm needs a size of 0 or more and a positive alignment");
        return;
    }
    if (!symbols.isLocal(common.name)) {
        symbols.addCommon(common.name, {.size = size, .align = align});
        return;
    }
    std::string const previous = layout.current().sectionName;
    layout.openSection(".bss");
    padTo(align, directive::Align{.line = common.line});
    run(directive::Label{.line = common.line, .name = common.name});
    symbols.setSize(common.name, size);
    if (!symbols.types().contains(symbols.key(common.name))) {
        symbols.setType(common.name, "object"); // as GNU as and llvm-mc type a local common
    }
    run(directive::Space{.line = common.line, .terms = {Term{.label = {}, .value = size}}});
    layout.openSection(previous);
}

void Assembler::run(const directive::File& file) {
    bom->fileName = file.name;
}

void Assembler::run(const directive::Attribute& attribute) {
    const std::optional<Elf>& elf = bom->machine.elf;
    if (!elf || !elf->attributes) {
        diagnostics->error(attribute.line, ".attribute: the machine file has no elf.attributes");
        return;
    }
    int tag = attribute.number;
    if (!attribute.tag.empty()) {
        auto const found = elf->attributes->tags.find(attribute.tag);
        if (found == elf->attributes->tags.end()) {
            diagnostics->error(attribute.line, "'" + attribute.tag + "' isn't one of the machine file's attribute tags");
            return;
        }
        tag = found->second;
    }
    if (attribute.text) {
        bom->attributes[tag] = *attribute.text;
    } else {
        bom->attributes[tag] = static_cast<uint64_t>(evaluate(attribute.value, attribute.line));
    }
}

// The source sets a machine file's e_flags flag (plan 0.2:E4.A11), as GNU
// as's .nodelay sets OR1K's EF_OR1K_NODELAY, wherever in the file it is.
void Assembler::run(const directive::ElfFlag& flag) {
    if (std::optional<Elf>& elf = bom->machine.elf) {
        elf->eFlags |= elf->flags.at(flag.name).value;
    }
}

void Assembler::run(const directive::Pic& option) {
    pic = option.on;
}

// An unpopped push at the end of the source is no error, as in GNU as and llvm-mc.
void Assembler::run(const directive::OptionStack& option) {
    if (option.push) {
        pushedOptions.emplace_back(pic, rvc);
    } else if (pushedOptions.empty()) {
        diagnostics->error(option.line, ".option pop with no .option push");
    } else {
        std::tie(pic, rvc) = pushedOptions.back();
        pushedOptions.pop_back();
    }
}

void Assembler::run(const directive::Compression& option) {
    if (option.on && !cpu->isa().compresses()) {
        diagnostics->error(option.line, ".option rvc needs the compressed forms: assemble with --model c");
    }
    rvc = option.on;
}

void Assembler::run(const directive::Ident& ident) {
    bom->idents.push_back(ident.text);
}

// .cfi_* (plan 0.2:E4.T3): a frame from .cfi_startproc to .cfi_endproc,
// each rule placed before the next line.
void Assembler::run(const directive::Cfi& cfi) {
    if (cfi.op == "sections") {
        bom->ehFrame = cfi.ehFrame;
        bom->debugFrame = cfi.debugFrame;
        return;
    }
    if (cfi.op == "startproc") {
        startFrame(cfi);
        return;
    }
    if (!openFrame) {
        diagnostics->error(cfi.line, "'.cfi_" + cfi.op + "' is outside a .cfi_startproc ... .cfi_endproc");
        return;
    }
    size_t const block = layout.currentIndex();
    if (block != openFrame->block) {
        diagnostics->error(cfi.line, "'.cfi_" + cfi.op + "' is in another section than its .cfi_startproc (line " +
                                         std::to_string(openFrame->line) + ")");
        return;
    }
    size_t const index = layout.sections()[block].lines.size();
    PlacedFrame& frame = *openFrame;
    if (cfi.op == "endproc") {
        frame.end = index;
        if (!frame.failed) {
            placedFrames.push_back(std::move(frame));
        }
        openFrame.reset();
        return;
    }
    if (frame.failed) {
        return;
    }
    if (std::optional<FrameRule> const rule = frameRule(cfi)) {
        frame.rules.push_back({.index = index, .rule = *rule});
    }
}

bool Assembler::startFrame(const directive::Cfi& cfi) {
    if (openFrame) {
        diagnostics->error(cfi.line, "'.cfi_startproc' inside another: no .cfi_endproc since line " +
                                         std::to_string(openFrame->line));
        return false;
    }
    size_t const block = layout.currentIndex();
    openFrame = PlacedFrame{.block = block, .start = layout.sections()[block].lines.size(), .line = cfi.line};
    if (!unwind) {
        std::string problem;
        unwind = ptasm::unwindRules(bom->machine, problem);
        if (!unwind) {
            if (!unwindReported) {
                diagnostics->error(cfi.line, ".cfi_startproc: " + problem);
                unwindReported = true;
            }
            openFrame->failed = true;
            return false;
        }
    }
    return true;
}

// The rule a .cfi_* line gives, its register by DWARF number; none, after
// an error, for one a frame can't hold.
std::optional<FrameRule> Assembler::frameRule(const directive::Cfi& cfi) {
    using Op = FrameRule::Op;
    static const std::map<std::string, Op> kOps = {
        {"def_cfa", Op::defCfa},   {"def_cfa_offset", Op::defCfaOffset}, {"def_cfa_register", Op::defCfaRegister},
        {"offset", Op::offset},     {"restore", Op::restore},              {"remember_state", Op::rememberState},
        {"restore_state", Op::restoreState},
    };
    if (!unwind) {
        return std::nullopt; // startFrame reported it
    }
    FrameRule rule{.op = kOps.at(cfi.op), .line = cfi.line};
    if (!cfi.registerName.empty()) {
        std::optional<int> const number = ptasm::dwarfNumber(bom->machine, cfi.registerName);
        if (!number) {
            diagnostics->error(cfi.line, "'" + cfi.registerName + "' has no DWARF register number (the machine "
                                                                    "file's \"dwarf\" for it)");
            return std::nullopt;
        }
        rule.reg = *number;
    } else if (cfi.reg) {
        rule.reg = *cfi.reg;
    }
    if (!cfi.value.empty()) {
        rule.value = evaluate(cfi.value, cfi.line);
    }
    if ((rule.op == Op::defCfa || rule.op == Op::defCfaOffset) && rule.value < 0) {
        diagnostics->error(cfi.line, "the CFA's offset is 0 or more, got " + std::to_string(rule.value));
        return std::nullopt;
    }
    if (rule.op == Op::offset && rule.value % unwind->dataAlign != 0) {
        diagnostics->error(cfi.line, "offset " + std::to_string(rule.value) + " isn't a multiple of the data alignment (" +
                                         std::to_string(unwind->dataAlign) + ")");
        return std::nullopt;
    }
    return rule;
}

// A line's offset in its section, after layout; past the last, the end.
size_t Assembler::offsetIn(size_t block, size_t index) const { // NOLINT(bugprone-easily-swappable-parameters) -- a section, then a line in it
    const Section& section = layout.sections()[block];
    if (index < section.lines.size()) {
        return static_cast<size_t>(section.lines[index].address - section.address);
    }
    if (section.lines.empty()) {
        return 0;
    }
    const Statement& last = section.lines.back();
    return static_cast<size_t>(last.address - section.address) + last.size;
}

void Assembler::placeFrames(const std::vector<size_t>& newIndex) {
    bom->frames.clear();
    for (const PlacedFrame& placed : placedFrames) {
        Frame frame{.section = newIndex[placed.block],
                    .start = offsetIn(placed.block, placed.start),
                    .end = offsetIn(placed.block, placed.end)};
        for (const PlacedRule& rule : placed.rules) {
            frame.rules.push_back(rule.rule);
            frame.rules.back().offset = offsetIn(placed.block, rule.index);
        }
        bom->frames.push_back(std::move(frame));
    }
}

void Assembler::run(const directive::Space& space) {
    // The fill (plan 0.2:E2.A9): a constant, its low byte, as GNU as and
    // llvm-mc write it (llvm-mc without GNU as's warning, and refusing a
    // label, as GNU as doesn't).
    std::optional<std::uint8_t> fill;
    // In .bss, which holds no bytes, both ignore it (GNU as warns).
    if (!space.fill.empty() && !isBssSectionName(layout.current().sectionName)) {
        if (std::ranges::any_of(space.fill, [&](const Term& term) {
                return !term.label.empty() && !symbols.isConstant(term.label);
            })) {
            diagnostics->error(space.line, ".SPACE's fill must be a constant");
            return;
        }
        constexpr int64_t kByte = 0xff;
        if (int64_t const value = evaluate(space.fill, space.line) & kByte; value != 0) {
            fill = static_cast<std::uint8_t>(value);
        }
    }
    // A size known only later (plan 0.2:E2.A2): sized by the re-layout,
    // which then runs whatever the machine file.
    if (namesLater(space.terms) || (variableSizes() && followsLayout(space.terms))) {
        layout.notePadding(Layout::PaddingRule{.fill = fill, .line = space.line, .space = space.terms});
        laterSpace = true;
        addStatement(Statement{.kind = Reserve{}, .size = 0, .lineNumber = space.line});
        return;
    }
    int64_t const count = evaluate(space.terms, space.line);
    if (count < 0) {
        diagnostics->error(space.line, ".SPACE needs a size of 0 or more, got " + std::to_string(count));
        return;
    }
    auto const size = static_cast<size_t>(count);
    if (fill) {
        addStatement(Statement{.kind = Bytes{}, .size = size, .bytes = std::vector<std::uint8_t>(size, *fill),
                               .lineNumber = space.line});
        return;
    }
    addStatement(Statement{.kind = Reserve{},
                           .size = size,
                           .bytes = std::vector<std::uint8_t>(size, 0x00),
                           .lineNumber = space.line});
}

void Assembler::run(const directive::Trace& trace) {
    std::cout << trace.text << '\n';
}

// Each name an instruction or data item uses that the file never defines
// is external, as GAS and llvm-mc make it -- except a .L name, a local
// label both assemblers require defined.
namespace {

// A line's operands, and a sequence's relocation target (plan 0.2:E3.T1).
std::vector<const Operand*> namedOperands(const Statement& line) {
    std::vector<const Operand*> named;
    if (const std::vector<Operand>* operands = operandsOf(line)) {
        for (const Operand& arg : *operands) {
            named.push_back(&arg);
        }
    }
    if (const Operand* target = sequenceTarget(line)) {
        named.push_back(target);
    }
    return named;
}

} // namespace

void Assembler::markUndefinedExternal() {
    for (const Section& block : layout.sections()) {
        for (const Statement& line : block.lines) {
            for (const Operand* arg : namedOperands(line)) {
                for (const Term& term : arg->terms) {
                    if (!term.label.empty() && !term.label.starts_with(".L") && !symbols.isKnown(term.label)) {
                        symbols.markImplicitExtern(term.label);
                    }
                }
            }
        }
    }
}

// Branch relaxation (plan 0.2:E3.T2): with every line in, each section is
// laid out again from its start and each jump whose chosen form doesn't
// reach its local target grows to the next form that does, until none
// grows; sizes only grow, so it ends. As LLVM's and GNU as's relaxation
// do, this finds the smallest layout. Only a machine file naming widths
// has forms that differ by reach.
void Assembler::relax() {
    constexpr int kMostPasses = 64;
    auto const repad = [this](const Layout::PaddingRule& rule, Statement& line) { padFor(rule, line.address, line); };
    for (int pass = 0; pass < kMostPasses; ++pass) {
        layout.reflow(symbols, repad);
        reevaluateLayoutEqus();
        bool grew = false;
        for (size_t block = 0; block < layout.sections().size(); ++block) {
            for (Statement& line : layout.sections()[block].lines) {
                grew = regrow(line, block, pass == 0) || grew;
            }
        }
        if (!grew && pass > 0) {
            return;
        }
    }
    diagnostics->error(0, "branch relaxation didn't settle in " + std::to_string(kMostPasses) + " passes");
}

// A line's form again, now that its local targets' distances and its
// constants are known; true if it grew. On the first pass a line whose
// constants pass 1 didn't know starts at its smallest form (it may
// shrink), as llvm-mc's do; after that, sizes only grow.
bool Assembler::regrow(Statement& line, size_t block, bool first) {
    Instruction* instruction = instructionOf(line);
    if (instruction == nullptr || line.size == 0) {
        return false;
    }
    // Only a line naming something can change: its target moved, it turned
    // out external (markUndefinedExternal), or a constant became known.
    bool const namesLabel = std::ranges::any_of(instruction->operands, [&](const Operand& arg) {
        return std::ranges::any_of(arg.terms, [&](const Term& term) { return !term.label.empty(); });
    });
    if (!namesLabel && !instruction->wide) {
        return false;
    }
    if (instruction->wide) {
        std::vector<std::optional<int64_t>> const targets = classifier.localTargets(line, block);
        // A global label's jump is relocated, so it takes the 32-bit form.
        bool const global = std::ranges::any_of(instruction->operands, [&](const Operand& arg) {
            return std::ranges::any_of(arg.terms, [&](const Term& term) {
                return !term.label.empty() && symbols.isGlobal(term.label);
            });
        });
        if (!global && encoder.fitsTargets(line, classifier.formOf(line, false, block), targets)) {
            return false;
        }
        auto const wide = instruction->wide;
        *instruction = *wide;
        instruction->constants = classifier.constantsOf(line);
        instruction->form = encoder.chooseForm(*instruction, classifier.formOf(line, false, block));
        line.size = encoder.sizeOf(line, instruction->form);
        line.bytes.assign(line.size, 0);
        return true;
    }
    std::vector<std::optional<int64_t>> const before = instruction->constants;
    std::vector<std::optional<int64_t>> const now = classifier.constantsNow(line);
    bool const learned = before.size() == now.size() && !std::ranges::equal(before, now);
    bool const restart = first && learned;
    instruction->constants = restart ? before : now;
    Encoder::Reach const reach{.line = &line, .targets = classifier.localTargets(line, block), .optimistic = restart};
    ptasm::Form const form =
        encoder.chooseForm(*instruction, classifier.formOf(line, false, block), &reach, restart ? 0 : line.size);
    instruction->constants = now;
    size_t const size = encoder.sizeOf(line, form);
    if (restart ? size == line.size : size <= line.size) {
        return false;
    }
    instruction->form = form;
    line.size = size;
    line.bytes.assign(size, 0);
    return true;
}

void Assembler::runPasses() {
    if (openFrame) {
        diagnostics->error(openFrame->line, "'.cfi_startproc' has no .cfi_endproc");
        openFrame.reset();
    }
    resolveLater();
    markUndefinedExternal();
    if (variableSizes() || laterSpace) {
        relax();
    }
    layout.layOutSections(symbols);
    reevaluateLayoutEqus();
    layout.checkAddressSpace(bom->machine.description.addressBits, *diagnostics);
    for (const directive::SymbolSize& size : pendingSizes) {
        symbols.setSize(size.name, evaluate(size.terms, size.line));
    }
    dumpLines();
    dumpSymbols();
    classifier.resolveOperands(layout.sections(), *diagnostics);
    encodeInstructions();
    dumpLines();
    dumpData();
}

void Assembler::recordDefinition(const std::string& name, size_t line) {
    definedAt.emplace(symbols.key(name), line);
}

void Assembler::noteFirstDefinition(const std::string& name) {
    if (auto const first = definedAt.find(symbols.key(name)); first != definedAt.end()) {
        diagnostics->note("'" + name + "' is first defined here", first->second);
    }
}

void Assembler::run(const directive::Label& label) {
    if (!symbols.addLabel(label.name, layout.address(), layout.currentIndex())) {
        diagnostics->error(label.line, commandLineNames.contains(symbols.key(label.name))
                                           ? "'" + label.name + "' is already defined by --defsym"
                                           : "'" + label.name + "' is already defined");
        noteFirstDefinition(label.name);
    } else {
        recordDefinition(label.name, label.line);
    }
    layout.noteLabel(label.line, label.name);
    addListingNote({.lineNumber = label.line, .kind = ListingNote::Kind::label, .name = label.name});
}

std::optional<int64_t> Assembler::knownValue(const Operand& operand) const {
    if (!operand.part.empty() || operand.type != ArgType::immediate) {
        return std::nullopt;
    }
    if (operand.terms.empty()) {
        return operand.value;
    }
    int64_t sum = 0;
    for (const Term& term : operand.terms) {
        int64_t value = term.value;
        if (!term.label.empty()) {
            std::optional<int64_t> const constant =
                symbols.isConstant(term.label) ? symbols.value(term.label) : std::nullopt;
            if (!constant) {
                return std::nullopt;
            }
            value = *constant;
        }
        sum += term.negated ? -value : value;
    }
    return sum;
}

namespace {

constexpr int kWidestTest = 64;

bool passes(const ptasm::Pseudo::Alternative& alternative, int64_t value) {
    if (alternative.test == "constant") {
        return true; // known: a constant
    }
    if (alternative.bits == 0) {
        return value == 0; // 0 fits in 0 bits, and nothing else does
    }
    if (alternative.bits >= kWidestTest) {
        return true;
    }
    int64_t const span = int64_t{1} << static_cast<unsigned>(alternative.bits);
    if (alternative.test == "fitsu") {
        return value >= 0 && value < span;
    }
    return value >= -(span / 2) && value < span / 2;
}

// What a field keeps of a part's value, as a number.
int64_t keptBits(const ptasm::FieldDef& field, int64_t value) {
    int lowest = kWidestTest;
    int top = 0;
    for (const ptasm::FieldPiece& piece : field.pieces) {
        lowest = std::min(lowest, piece.valueLsb);
        top = std::max(top, piece.valueLsb + piece.bits);
    }
    if (field.round && lowest > 0) {
        value += int64_t{1} << static_cast<unsigned>(lowest - 1);
    }
    uint64_t kept = 0;
    for (const ptasm::FieldPiece& piece : field.pieces) {
        uint64_t const bits = (static_cast<uint64_t>(value) >> static_cast<unsigned>(piece.valueLsb)) &
                              ((uint64_t{1} << static_cast<unsigned>(piece.bits)) - 1);
        kept |= bits << static_cast<unsigned>(piece.valueLsb - lowest);
    }
    int const width = top - lowest;
    if (field.isSigned && width > 0 && width < kWidestTest && ((kept >> static_cast<unsigned>(width - 1)) & 1U) != 0) {
        return static_cast<int64_t>(kept) - (int64_t{1} << static_cast<unsigned>(width));
    }
    return static_cast<int64_t>(kept);
}

// The line's operand at each of the pseudo-instruction's positions (an
// AT&T scaled index's first entry).
std::vector<const Operand*> operandsByPosition(const Instruction& source, size_t count) {
    std::vector<const Operand*> byPosition(count, nullptr);
    for (const Operand& arg : source.operands) {
        if (arg.type != ArgType::none && arg.operand < count && byPosition[arg.operand] == nullptr) {
            byPosition[arg.operand] = &arg;
        }
    }
    return byPosition;
}

// The line's operand `whole` as written, at `position`, given `part`
// if not empty; each of its entries (an AT&T scaled index has two).
void addWhole(size_t whole, const std::string& part, size_t position, const Instruction& source,
              std::vector<Operand>& into) {
    for (const Operand& arg : source.operands) {
        if (arg.type != ArgType::none && arg.operand == whole) {
            Operand copy = arg;
            copy.operand = position;
            if (!part.empty()) {
                copy.part = part;
            }
            into.push_back(std::move(copy));
        }
    }
}

// A step's register: the line's operand's, or a fixed one.
void setRegister(const ptasm::Pseudo::StepOperand& step, const std::vector<const Operand*>& byPosition,
                 Operand& data) {
    if (step.regOperand) {
        if (const Operand* reg = byPosition[*step.regOperand]) {
            data.value = reg->value;
            data.label = reg->label;
            data.regEntry = reg->regEntry;
        }
    } else if (step.reg) {
        data.value = *step.reg;
        data.label = step.regText;
        data.regEntry = step.regEntry;
    }
}

// A step's numbers: constants, and the line's operands' terms, each
// subtracted when the step subtracts it.
void addTerms(const ptasm::Pseudo::StepOperand& step, const std::vector<const Operand*>& byPosition,
              const std::vector<std::string>& stepLabels, std::vector<Term>& into) {
    for (const ptasm::Pseudo::StepTerm& term : step.terms) {
        if (!term.labelRef.empty()) {
            into.push_back(Term{.label = stepLabels.at(term.step), .negated = term.negated});
            continue;
        }
        if (!term.operand) {
            into.push_back(Term{.label = {}, .value = term.value, .negated = term.negated});
            continue;
        }
        const Operand* value = byPosition[*term.operand];
        if (value == nullptr) {
            continue;
        }
        if (value->terms.empty()) {
            into.push_back(Term{.label = {}, .value = value->value, .negated = term.negated});
            continue;
        }
        for (Term written : value->terms) {
            written.negated = written.negated != term.negated;
            into.push_back(std::move(written));
        }
    }
}

// The mode a built operand has, as the source parser decides it.
ArgType typeOf(const ptasm::Pseudo::StepOperand& step, bool hasTerms) {
    bool const hasRegister = step.reg.has_value() || step.regOperand.has_value();
    bool const indirect = step.depth == 2;
    if (step.depth == 0) {
        return hasRegister ? ArgType::reg : ArgType::immediate;
    }
    if (step.pc) {
        return indirect ? ArgType::relativeIndirect : ArgType::relative;
    }
    if (!hasRegister) {
        return ArgType::direct;
    }
    if (!hasTerms) {
        return ArgType::registerIndirect;
    }
    return indirect ? ArgType::indexedIndirect : ArgType::indexed;
}

// A step's operand, built from the line's operands (plan 0.2:E5.T4):
// what the source parser would have made of the expansion's text, the
// line's operands put in. Appended to `into`, at `position`.
void addStepOperand(const ptasm::Pseudo::StepOperand& step, size_t position, const Instruction& source,
                    const std::vector<const Operand*>& byPosition, const std::vector<std::string>& stepLabels,
                    std::vector<Operand>& into) {
    if (step.whole) {
        addWhole(*step.whole, step.part, position, source, into);
        return;
    }
    Operand data;
    data.operand = position;
    data.part = step.part;
    setRegister(step, byPosition, data);
    addTerms(step, byPosition, stepLabels, data.terms);
    data.type = typeOf(step, !data.terms.empty());
    into.push_back(std::move(data));
}

std::string acceptedForms(const ptasm::Pseudo& pseudo) {
    std::string accepted;
    for (const std::string& text : pseudo.formTexts) {
        accepted += accepted.empty() ? "" : "; ";
        accepted += text;
    }
    return accepted;
}

} // namespace

const ptasm::Pseudo::Alternative* Assembler::chooseAlternative(const ptasm::Pseudo& pseudo, const ptasm::Form& form,
                                                               const std::vector<const Operand*>& byPosition) const {
    for (const ptasm::Pseudo::Alternative& alternative : pseudo.alternatives) {
        if (alternative.test.empty()) {
            return &alternative;
        }
        if (alternative.test == "isPic") {
            if (pic) {
                return &alternative;
            }
            continue;
        }
        if (!ptasm::appliesTo(alternative, form)) {
            continue;
        }
        const Operand* tested = byPosition[alternative.operand];
        std::optional<int64_t> value = tested != nullptr ? knownValue(*tested) : std::nullopt;
        if (value && !alternative.part.empty()) {
            value = partValue(alternative, form, *value);
        }
        if (value && passes(alternative, *value)) {
            return &alternative;
        }
    }
    return nullptr; // the loader requires a last, general alternative
}

// The bits an address part keeps of `value`, as the field the loader
// found for it keeps them (its rounding, then its pieces, sign-extended
// if the field is signed).
std::optional<int64_t> Assembler::partValue(const ptasm::Pseudo::Alternative& tested, const ptasm::Form& form,
                                            int64_t value) const {
    auto const field = tested.partField.find(form);
    if (field == tested.partField.end()) {
        return std::nullopt;
    }
    const ptasm::FieldDef* definition = cpu->isa().field(field->second);
    return definition != nullptr ? std::optional<int64_t>(keptBits(*definition, value)) : std::nullopt;
}

// A line's form as a pseudo-instruction lists it. A CPU whose forms name
// a register (RISC-V's c: x2) gives each register operand its width, which
// a pseudo-instruction's plain "reg" doesn't hold.
ptasm::Form Assembler::pseudoForm(const Statement& line, const ptasm::Pseudo& pseudo) const {
    ptasm::Form form = classifier.formOf(line, false);
    if (pseudo.forms.contains(form)) {
        return form;
    }
    ptasm::Form plain = form;
    for (ptasm::Mode& mode : plain) {
        mode.bits.clear();
        mode.width = 0;
    }
    return pseudo.forms.contains(plain) ? plain : form;
}

// NOLINTBEGIN(misc-no-recursion): an expansion's instructions are real
// ones (the loader checks), so addStatement recurses at most once.
bool Assembler::expandPseudo(const Statement& line, const ptasm::Pseudo& pseudo) {
    const Instruction& source = *instructionOf(line);
    ptasm::Form const form = pseudoForm(line, pseudo);
    if (!pseudo.forms.contains(form)) {
        diagnostics->error(line.lineNumber, source.mnemonic + " has no '" + ptasm::formText(form) + "' form");
        diagnostics->note(source.mnemonic + " accepts: " + acceptedForms(pseudo));
        return false;
    }
    std::vector<const Operand*> const byPosition = operandsByPosition(source, pseudo.names.size());
    const ptasm::Pseudo::Alternative* chosen = chooseAlternative(pseudo, form, byPosition);
    if (chosen == nullptr) {
        return false;
    }
    bool added = true;
    size_t const parts = chosen->steps.size();
    // A labelled step's label, this expansion's own: named so no source can name it.
    std::vector<std::string> stepLabels(parts);
    for (size_t index = 0; index < parts; ++index) {
        if (chosen->steps[index].labelled) {
            stepLabels[index] = ".Lstep@" + std::to_string(++expansionLabels);
        }
    }
    for (size_t index = 0; index < parts; ++index) {
        const ptasm::Pseudo::Step& step = chosen->steps[index];
        Instruction instruction{.mnemonic = step.mnemonic, .form = {}, .operands = {}};
        for (size_t position = 0; position < step.operands.size(); ++position) {
            addStepOperand(step.operands[position], position, source, byPosition, stepLabels, instruction.operands);
        }
        if (!stepLabels[index].empty()) {
            run(directive::Label{.line = line.lineNumber, .name = stepLabels[index]});
        }
        Statement part{.kind = std::move(instruction)};
        part.lineNumber = line.lineNumber;
        part.expansion = Statement::Expansion{.mnemonic = source.mnemonic, .part = index + 1, .parts = parts};
        part.expansion->covered = !chosen->relocation.empty();
        if (index == 0 && !chosen->relocation.empty() && chosen->relocationOperand < byPosition.size() &&
            byPosition[chosen->relocationOperand] != nullptr) {
            part.expansion->relocation = chosen->relocation;
            part.expansion->target = *byPosition[chosen->relocationOperand];
        }
        added = addStatement(std::move(part)) && added;
    }
    return added;
}

// As llvm-mc: a pseudo-instruction's address part of a number (li's %hi and
// %lo) is known when it is compressed, one written in the source isn't. The
// instruction with those parts as the numbers they are.
Instruction Assembler::numberParts(const Statement& line, std::vector<std::optional<int64_t>>& constants) {
    const Instruction* instruction = instructionOf(line);
    const auto* forms = cpu->isa().formsMap(instruction->mnemonic);
    // The part's own form says which field keeps which bits.
    auto const own = line.expansion && forms != nullptr
                         ? forms->find(encoder.chooseForm(*instruction, classifier.formOf(line, false)))
                         : decltype(forms->end()){};
    Instruction known = *instruction;
    for (Operand& arg : known.operands) {
        if (!line.expansion || forms == nullptr || own == forms->end() || arg.part.empty() || arg.operand >= constants.size() ||
            std::ranges::any_of(arg.terms, [](const Term& term) { return !term.label.empty(); })) {
            continue;
        }
        for (const auto& [name, where] : own->second.operandFields) {
            const ptasm::FieldDef* field = cpu->isa().field(name);
            if (field != nullptr && std::cmp_equal(where.position, arg.operand)) {
                int64_t sum = 0;
                for (const Term& term : arg.terms) {
                    sum += term.negated ? -term.value : term.value;
                }
                int64_t const kept = keptBits(*field, sum);
                constants[arg.operand] = kept;
                arg.terms = {Term{.value = kept}};
                arg.part.clear();
            }
        }
    }
    return known;
}

void Assembler::keepWide(Instruction& instruction, const ptasm::Pseudo::Step& same) const {
    // Written compressed, only a label widens it: a number or `.+n`
    // stays 16 bits, as llvm-mc.
    bool const labelled = std::ranges::any_of(instruction.operands, [](const Operand& arg) {
        return arg.terms.size() == 1 && !arg.terms.front().label.empty();
    });
    if (labelled && encoder.hasTarget(instruction.mnemonic)) {
        instruction.wide = widened(instruction, same);
    }
}

// A compressed instruction as the 32-bit one its first "same" names.
std::shared_ptr<const Instruction> Assembler::widened(const Instruction& instruction, const ptasm::Pseudo::Step& same) {
    size_t count = 0;
    for (const Operand& arg : instruction.operands) {
        count = std::max(count, arg.operand + 1);
    }
    std::vector<const Operand*> const byPosition = operandsByPosition(instruction, count);
    Instruction wide{.mnemonic = same.mnemonic, .form = {}, .operands = {}};
    for (size_t position = 0; position < same.operands.size(); ++position) {
        addStepOperand(same.operands[position], position, instruction, byPosition, {}, wide.operands);
    }
    return std::make_shared<const Instruction>(std::move(wide));
}

// The "c" model (plan 0.3:E20.T106): an instruction matching one of a
// compressed form's "same" entries is written as that form, the one with the
// fewest fixed operands. A jump or branch keeps its 32-bit instruction for
// the layout, a compressed one written directly included.
void Assembler::compress(Statement& line) {
    Instruction* instruction = instructionOf(line);
    if (instruction == nullptr || !cpu->isa().compresses() ||
        (line.expansion && line.expansion->covered)) {
        return;
    }
    if (const ptasm::Pseudo::Step* same = cpu->isa().sameOf(instruction->mnemonic)) {
        keepWide(*instruction, *same);
        return;
    }
    const std::vector<ptasm::Compression>* list = cpu->isa().compressions(instruction->mnemonic);
    if (list == nullptr || !rvc) {
        return;
    }
    std::vector<std::optional<int64_t>> constants = classifier.constantsOf(line);
    Instruction const known = numberParts(line, constants);
    std::optional<Instruction> best;
    size_t bestFixed = 0;
    for (const ptasm::Compression& entry : *list) {
        for (bool const swapped : {false, true}) {
            if (swapped && !entry.swap) {
                continue;
            }
            std::optional<std::pair<Instruction, size_t>> found =
                encoder.compressed(known, constants, entry, swapped);
            if (found && (!best || found->second < bestFixed)) {
                best = std::move(found->first);
                bestFixed = found->second;
            }
        }
    }
    if (best) {
        const ptasm::Pseudo::Step* same = cpu->isa().sameOf(best->mnemonic);
        if (same != nullptr && encoder.hasTarget(best->mnemonic)) {
            best->wide = widened(*best, *same);
        }
        *instruction = std::move(*best);
    }
}

// AT&T's suffixes and aliases, and Intel's width words, by the machine
// file's tables (plan 0.2:E1.T2): `movl` is MOV, 32 bits; `dword ptr` 32.
bool Assembler::resolveWidths(Statement& line) {
    Instruction& instruction = *instructionOf(line);
    const SyntaxTables& tables = bom->machine.syntaxes;
    for (Operand& arg : instruction.operands) {
        if (arg.widthWord.empty()) {
            continue;
        }
        std::string word = arg.widthWord;
        std::ranges::transform(word, word.begin(), [](unsigned char letter) { return std::tolower(letter); });
        auto const found = tables.intelWidths.find(word);
        if (found == tables.intelWidths.end()) {
            diagnostics->error(line.lineNumber, "'" + arg.widthWord + " ptr' isn't a width this machine file names");
            return false;
        }
        arg.bits = found->second;
    }
    if (syntax != Syntax::att || cpu->isa().hasMnemonic(instruction.mnemonic) ||
        cpu->isa().pseudo(instruction.mnemonic) != nullptr) {
        return true;
    }
    std::string lower = instruction.mnemonic;
    std::ranges::transform(lower, lower.begin(), [](unsigned char letter) { return std::tolower(letter); });
    if (auto const alias = tables.attAliases.find(lower); alias != tables.attAliases.end()) {
        instruction.mnemonic = alias->second.as;
        instruction.memoryWidth = alias->second.memory;
        return true;
    }
    for (const auto& [suffix, width] : tables.attSuffixes) {
        if (lower.size() > suffix.size() && lower.ends_with(suffix)) {
            std::string const base = instruction.mnemonic.substr(0, instruction.mnemonic.size() - suffix.size());
            if (cpu->isa().hasMnemonic(base)) {
                instruction.mnemonic = base;
                instruction.width = width;
                return registersAgree(line);
            }
        }
    }
    return true; // not an instruction: reported when it is sized
}

// With no memory operand, an AT&T suffix's width must be one of the
// register operands' (`addl $1, %rax` is an error; a shift's %cl may
// differ from the others). With one, the suffix is the memory's width.
bool Assembler::registersAgree(const Statement& line) {
    const Instruction& instruction = *instructionOf(line);
    bool anyRegister = false;
    for (const Operand& arg : instruction.operands) {
        if (arg.type != ArgType::reg && arg.type != ArgType::immediate && arg.type != ArgType::none) {
            return true; // a memory operand
        }
    }
    for (const Operand& arg : instruction.operands) {
        if (arg.type == ArgType::reg) {
            if (encoder.registerBits(arg) == instruction.width) {
                return true;
            }
            anyRegister = true;
        }
    }
    if (anyRegister) {
        diagnostics->error(line.lineNumber, "the suffix says " + std::to_string(instruction.width) +
                                                " bits, and no register operand is " +
                                                std::to_string(instruction.width) + "-bit");
        return false;
    }
    return true;
}

// A data or bytes line that is all zeros, known now (no label in it).
bool Assembler::onlyZeros(const Statement& line) {
    if (const Data* slots = dataOf(line)) {
        return std::ranges::all_of(slots->operands, [&](const Operand& arg) {
            return std::ranges::all_of(arg.terms, [&](const Term& term) {
                return term.label.empty() && term.value == 0;
            });
        });
    }
    return instructionOf(line) == nullptr && std::ranges::all_of(line.bytes, [](std::uint8_t byte) { return byte == 0; });
}

namespace {

bool sameName(const std::string& left, const std::string& right) {
    return std::ranges::equal(left, right, [](unsigned char one, unsigned char other) {
        return std::toupper(one) == std::toupper(other);
    });
}

// One space word alone, as a form's operand: `spr` in `reg, reg, spr`.
bool isSpaceOperand(const ptasm::Form& form, size_t position, const std::string& space) {
    return position < form.size() && form[position].depth == 0 && form[position].words.size() == 1 &&
           ptasm::spaceOf(form[position], 0) == space;
}

} // namespace

bool Assembler::takesSpace(const std::string& mnemonic, size_t position, const std::string& space) const {
    if (const ptasm::Pseudo* pseudo = cpu->isa().pseudo(mnemonic)) {
        if (std::ranges::any_of(pseudo->forms,
                                [&](const ptasm::Form& form) { return isSpaceOperand(form, position, space); })) {
            return true;
        }
    }
    const std::map<ptasm::Form, ptasm::Encoding>* forms = cpu->isa().formsMap(mnemonic);
    return forms != nullptr && std::ranges::any_of(*forms, [&](const auto& entry) {
               return isSpaceOperand(entry.first, position, space);
           });
}

void Assembler::nameSpaceRegisters(Statement& line) const {
    Instruction& instruction = *instructionOf(line);
    const std::vector<Register>& registers = bom->machine.registers;
    for (Operand& arg : instruction.operands) {
        bool const bareName = (arg.type == ArgType::immediate || arg.type == ArgType::direct) && arg.part.empty() &&
                              arg.terms.size() == 1 && !arg.terms.front().label.empty() &&
                              !arg.terms.front().negated;
        if (!bareName) {
            continue;
        }
        for (size_t index = 0; index < registers.size(); ++index) {
            const Register& entry = registers[index];
            if (entry.space.empty() || !sameName(entry.name, arg.terms.front().label) ||
                !takesSpace(instruction.mnemonic, arg.operand, entry.space)) {
                continue;
            }
            arg.type = ArgType::immediate;
            arg.label = arg.terms.front().label;
            arg.terms = {Term{.value = entry.index}};
            arg.regEntry = static_cast<uint16_t>(index);
            break;
        }
    }
}

bool Assembler::addStatement(Statement line) {
    if (instructionOf(line) != nullptr && !resolveWidths(line)) {
        return false;
    }
    if (instructionOf(line) != nullptr) {
        nameSpaceRegisters(line);
    }
    if (const Instruction* instruction = instructionOf(line)) {
        if (const ptasm::Pseudo* pseudo = cpu->isa().pseudo(instruction->mnemonic)) {
            if (!pseudo->partial || pseudo->forms.contains(pseudoForm(line, *pseudo))) {
                return expandPseudo(line, *pseudo);
            }
        }
    }

		// Checked before any encoding: an out-of-range register in any arg
		// skips the line entirely (no bytes, no address advance).
		static const std::vector<Operand> kNone;
		const std::vector<Operand>* operands = operandsOf(line);
		for (Operand const& arg : operands != nullptr ? *operands : kNone) {
			if (classifyArgType(arg.type).hasReg && arg.value >= bom->machine.description.regCount) {
				diagnostics->error(line.lineNumber, "register 'R" + std::to_string(arg.value) +
				                                        "' is out of range; this CPU has R0-R" +
				                                        std::to_string(bom->machine.description.regCount - 1));
				return false;
			}
		}

		compress(line);
		line.address = layout.address();
		if (Instruction* instruction = instructionOf(line)) {
			instruction->constants = classifier.constantsOf(line);
			instruction->form = encoder.chooseForm(*instruction, classifier.formOf(line, false));
		}
		encoder.computeSize(line);
		if (line.size > 0 && !isReserved(line) && isBssSectionName(layout.current().sectionName)) {
			// Zeros are space, as GAS and llvm-mc take them (clang's .quad 0 in .bss).
			if (!onlyZeros(line)) {
				diagnostics->error(line.lineNumber, "'" + layout.current().sectionName +
				                                        "' holds no file bytes; only zeros, .SPACE and .ALIGN may go in it");
				return false;
			}
			line.kind = Reserve{};
			line.bytes.assign(line.size, 0);
		}
		layout.place(std::move(line));

		return true;
	};

// NOLINTEND(misc-no-recursion)

int Assembler::addressSlotBytes() const {
        int bytes = 1;
        while (bytes * kBitsPerByte < bom->machine.description.addressBits) {
            bytes *= 2;
        }
        return bytes;
    }

void Assembler::encodeInstructions(){
		for (size_t blockIndex = 0; blockIndex < layout.sections().size(); ++blockIndex) {
			encoder.startSection();
			std::vector<Statement*> paired; // a %pcrel_lo before its %pcrel_hi
			for (Statement& line : layout.sections()[blockIndex].lines) {
				if (Instruction* instruction = instructionOf(line)) {
					Encoder::Reach const reach{.line = &line, .targets = classifier.localTargets(line, blockIndex)};
					instruction->form =
					    encoder.chooseForm(*instruction, classifier.formOf(line, true), &reach, line.size);
					if (encoder.encodeFirst(line)) {
						paired.push_back(&line);
					}
				} else if (dataOf(line) != nullptr) {
					encoder.encodeData(line);
				}
			}
			for (Statement* line : paired) {
				encoder.encodeAgain(*line);
			}
		}
	}

void Assembler::dumpSymbols() {
        if (!verbose) {
            return;
        }
		for (const auto& pair : symbols.values()) {
            std::cout << pair.first << " : " << "0x" << std::setw(kAddressHexDigits) << std::setfill('0')
                      << std::hex << pair.second << '\n';
        }
	}

void Assembler::dumpLines() {
        if (!verbose) {
            return;
        }
        for (Section const& block : layout.sections()) {
            for (Statement const& line : block.lines) {
                std::cout << " ";
                std::cout << (instructionOf(line) != nullptr ? instructionOf(line)->mnemonic : "") << " ";
                static const std::vector<Operand> kNone;
                for (Operand const& arg : operandsOf(line) != nullptr ? *operandsOf(line) : kNone) {
                    dumpOperand(arg);
                }
                std::cout << " [";
                for (std::uint8_t const byte : line.bytes) {
                    std::cout << "0x" << std::setw(2) << std::setfill('0') << std::hex << (int(byte) & kByteMask) << ", ";
                }
                std::cout << "] 0x";
                std::cout << line.address << " ";
                std::cout << line.size << '\n';
            }
        }
    };

void Assembler::dumpData(){
        if (!verbose) {
            return;
        }
        std::cout << '\n';
        int count = 0;
        for (Section const& block : layout.sections()) {
            for (Statement const& line : block.lines) {
                for (uint8_t const data : line.bytes) {
                    std::cout << "0x" << std::setw(2) << std::setfill('0') << std::hex
                              << (int(data) & kByteMask) << ":" << std::bitset<kBitsPerByte>(int(data) & kByteMask) << " ";
                    count++;
                    if (count > kBytesPerDumpLine) {
                        count = 0;
                        std::cout << '\n';
                    }
                }
            }
        }
        std::cout << '\n';
    }

const Bom& Assembler::getBom() {
    // Drop any section nothing was added to (a .section/.ORG with nothing
    // after it, or an empty program), renumbering the symbols' sections to the
    // surviving sections' new indices.
    std::vector<Section> result;
    std::vector<size_t> newIndex(layout.sections().size());
    for (size_t i = 0; i < layout.sections().size(); ++i) {
        newIndex[i] = result.size();
        if (layout.occupied(i)) {
            result.push_back(layout.sections()[i]);
        }
    }

    std::vector<std::string> const names = layout.sectionNames();
    for (size_t i = 0; i < layout.sections().size(); ++i) {
        if (layout.occupied(i)) {
            result[newIndex[i]].sectionName = names[i];
            result[newIndex[i]].isAbsolute = layout.sections()[i].sectionName.empty();
        }
    }
    std::vector<ListingNote> notes = listingNotes;
    for (ListingNote& note : notes) {
        note.section = newIndex[note.section];
    }

    bom->sections = std::move(result);
    bom->symbols = symbols;
    bom->symbols.renumberSections(newIndex);
    bom->symbols.dropFormulas();
    bom->sourceLines = sourceLines;
    bom->listingNotes = std::move(notes);
    placeFrames(newIndex);
    return *bom;
}

void Assembler::setSourceText(const std::string& text) {
        sourceLines.clear();
        std::stringstream stream(text);
        for (std::string line; std::getline(stream, line);) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            sourceLines.push_back(line);
        }
    }

void Assembler::addListingNote(ListingNote note) {
        note.section = layout.currentIndex();
        listingNotes.push_back(std::move(note));
    }
