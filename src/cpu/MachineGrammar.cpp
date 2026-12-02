#include "ptasm/cpu/MachineGrammar.h"
#include "ptasm/cpu/Semantics.h"

#include <antlr4-runtime.h>

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <iterator>
#include <utility>
#include <vector>

#include "generated/ptasmMachineLexer.h"
#include "generated/ptasmMachineParser.h"

namespace ptasm {
namespace {

// Keeps the first syntax error, for the message.
class FirstError : public antlr4::BaseErrorListener {
public:
    void syntaxError(antlr4::Recognizer* /*recognizer*/, antlr4::Token* /*offendingSymbol*/, size_t /*line*/,
                     size_t column, const std::string& message, std::exception_ptr /*error*/) override {
        if (text.empty()) {
            text = "at column " + std::to_string(column + 1) + ": " + message;
        }
    }
    [[nodiscard]] const std::string& first() const { return text; }

private:
    std::string text;
};

// One parse of `source` by an entry rule. The tree lives as long as this.
class Parse {
public:
    explicit Parse(std::string_view source)
        : input(std::string(source)), lexer(&input), tokens(&lexer), parser(&tokens) {
        lexer.removeErrorListeners();
        lexer.addErrorListener(&errors);
        parser.removeErrorListeners();
        parser.addErrorListener(&errors);
    }
    Parse(const Parse&) = delete;
    Parse(Parse&&) = delete;
    Parse& operator=(const Parse&) = delete;
    Parse& operator=(Parse&&) = delete;
    ~Parse() = default;

    ptasmMachineParser& rules() { return parser; }
    [[nodiscard]] const std::string& error() const { return errors.first(); }

private:
    antlr4::ANTLRInputStream input;
    ptasmMachineLexer lexer;
    antlr4::CommonTokenStream tokens;
    ptasmMachineParser parser;
    FirstError errors;
};

// A word's choices as groups: each address part its own, and the names
// next to each other together ("imm|local|reloc", then "@plt(local|reloc)").
PatternWord wordOf(ptasmMachineParser::PatternWordContext* context) {
    std::vector<PatternChoice> groups;
    for (ptasmMachineParser::WordChoiceContext* choice : context->wordChoice()) {
        if (ptasmMachineParser::AddressPartContext* part = choice->addressPart()) {
            PatternChoice& group = groups.emplace_back();
            std::string const sigil = part->getStart()->getText();
            group.part = (sigil == "%" || sigil == "@" ? sigil : "") + part->NAME()->getText();
            for (ptasmMachineParser::ValueNameContext* name : part->alternatives()->valueName()) {
                group.names.push_back(name->getText());
            }
            continue;
        }
        if (groups.empty() || !groups.back().part.empty()) {
            groups.emplace_back();
        }
        groups.back().names.push_back(choice->valueName()->getText());
    }
    PatternWord word{.names = std::move(groups.front().names), .part = std::move(groups.front().part)};
    word.more.assign(std::make_move_iterator(groups.begin() + 1), std::make_move_iterator(groups.end()));
    return word;
}

std::optional<int64_t> numberOf(const std::string& text);

PatternOperand operandOf(ptasmMachineParser::PatternOperandContext* context) {
    PatternOperand operand;
    if (context->NAME() != nullptr) {
        operand.name = context->NAME()->getText();
    }
    ptasmMachineParser::PatternModeContext* mode = context->patternMode();
    if (mode->patternWord() != nullptr) {
        operand.words.push_back(wordOf(mode->patternWord()));
        return operand;
    }
    for (antlr4::tree::ParseTree* child : mode->children) {
        if (child != nullptr && child->getText() == "[") {
            ++operand.depth;
        }
    }
    if (mode->patternAddress() == nullptr) {
        return operand;
    }
    if (mode->NUMBER() != nullptr) {
        operand.width = static_cast<int>(numberOf(mode->NUMBER()->getText()).value_or(0));
    }
    bool scaled = false;
    for (antlr4::tree::ParseTree* child : mode->patternAddress()->children) {
        if (child == nullptr) {
            continue;
        }
        if (auto* word = dynamic_cast<ptasmMachineParser::PatternWordContext*>(child)) {
            operand.words.push_back(wordOf(word));
            operand.words.back().scale = scaled;
            scaled = false;
        } else if (child->getText() == "*") {
            scaled = true;
        }
    }
    return operand;
}

size_t columnOf(antlr4::ParserRuleContext* context) {
    return context->getStart()->getCharPositionInLine() + 1;
}

constexpr int kDecimalRadix = 10;
constexpr int kHexRadix = 16;
constexpr int kBinaryRadix = 2;

std::optional<int64_t> numberOf(const std::string& text) {
    int radix = kDecimalRadix;
    std::string_view digits = text;
    if (digits.starts_with("0x") || digits.starts_with("0X")) {
        radix = kHexRadix;
        digits.remove_prefix(2);
    } else if (digits.starts_with("0b") || digits.starts_with("0B")) {
        radix = kBinaryRadix;
        digits.remove_prefix(2);
    }
    uint64_t value = 0;
    for (char const digit : digits) {
        int const place = std::isdigit(static_cast<unsigned char>(digit)) != 0 ? digit - '0'
                                                                               : std::tolower(digit) - 'a' + kDecimalRadix;
        if (value > (UINT64_MAX - static_cast<uint64_t>(place)) / static_cast<uint64_t>(radix)) {
            return std::nullopt;
        }
        value = (value * static_cast<uint64_t>(radix)) + static_cast<uint64_t>(place);
    }
    return static_cast<int64_t>(value);
}

// Builds a call's node; a placeholder left unfilled is an error.
// NOLINTBEGIN(misc-no-recursion): a call's arguments are calls.
std::optional<SemNode> callOf(ptasmMachineParser::CallContext* context, std::string& error);

std::optional<SemNode> valueOf(ptasmMachineParser::ValueContext* context, std::string& error) {
    if (context->call() != nullptr) {
        return callOf(context->call(), error);
    }
    if (context->placeholder() != nullptr) {
        error = "at column " + std::to_string(columnOf(context)) + ": " + context->getText() + " has no semArgs value";
        return std::nullopt;
    }
    SemNode node{.column = columnOf(context)};
    if (context->NUMBER() != nullptr) {
        std::optional<int64_t> const number = numberOf(context->NUMBER()->getText());
        if (!number) {
            error = "at column " + std::to_string(node.column) + ": " + context->getText() + " doesn't fit in 64 bits";
            return std::nullopt;
        }
        node.kind = SemNode::Kind::number;
        node.number = context->getStart()->getText() == "-" ? -*number : *number;
        return node;
    }
    node.name = context->getText(); // a dotted name or $n
    return node;
}

std::optional<SemNode> callOf(ptasmMachineParser::CallContext* context, std::string& error) {
    SemNode node{.kind = SemNode::Kind::call, .column = columnOf(context)};
    if (context->callee()->placeholder() != nullptr) {
        error = "at column " + std::to_string(node.column) + ": " + context->callee()->getText() +
                " has no semArgs value";
        return std::nullopt;
    }
    node.name = context->callee()->getText();
    for (ptasmMachineParser::ValueContext* value : context->value()) {
        std::optional<SemNode> argument = valueOf(value, error);
        if (!argument) {
            return std::nullopt;
        }
        node.args.push_back(std::move(*argument));
    }
    return node;
}
// NOLINTEND(misc-no-recursion)

std::string choiceText(const std::vector<std::string>& names, const std::string& part) {
    std::string text;
    for (const std::string& name : names) {
        if (!text.empty()) {
            text += '|';
        }
        text += name;
    }
    return part.empty() ? text : part + "(" + text + ")";
}

std::string wordText(const PatternWord& word) {
    std::string text = choiceText(word.names, word.part);
    for (const PatternChoice& group : word.more) {
        text += "|" + choiceText(group.names, group.part);
    }
    return text;
}

// An asmValue with no address part: a number or a name.
std::optional<ExpansionValue> plainValueOf(ptasmMachineParser::AsmValueContext* context, std::string& error) {
    ExpansionValue value;
    if (context->asmValue() != nullptr) {
        error = "at column " + std::to_string(columnOf(context)) + ": an address part inside another";
        return std::nullopt;
    }
    if (context->NUMBER() != nullptr) {
        std::optional<int64_t> const number = numberOf(context->NUMBER()->getText());
        if (!number) {
            error = "at column " + std::to_string(columnOf(context)) + ": '" + context->NUMBER()->getText() +
                    "' is too large";
            return std::nullopt;
        }
        bool const minus = context->getStart()->getText() == "-";
        value.number = minus ? -*number : *number;
        return value;
    }
    if (context->LABEL_REF() != nullptr) {
        value.labelRef = context->LABEL_REF()->getText();
        return value;
    }
    value.name = context->NAME()->getText();
    return value;
}

// An asmValue: a number, a name, or either inside one address part.
std::optional<ExpansionValue> expansionValueOf(ptasmMachineParser::AsmValueContext* context, std::string& error) {
    ptasmMachineParser::AsmValueContext* inner = context->asmValue();
    if (inner == nullptr) {
        return plainValueOf(context, error);
    }
    std::optional<ExpansionValue> value = plainValueOf(inner, error);
    if (!value) {
        return std::nullopt;
    }
    std::string part = context->NAME()->getText();
    for (char& letter : part) {
        letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    }
    value->part = (context->getStart()->getText() == "%" ? "%" : "") + part;
    return value;
}

std::optional<ExpansionOperand> expansionOperandOf(ptasmMachineParser::AsmOperandContext* context,
                                                   std::string& error) {
    ExpansionOperand operand;
    if (context->asmValue() != nullptr) {
        std::optional<ExpansionValue> value = expansionValueOf(context->asmValue(), error);
        if (!value) {
            return std::nullopt;
        }
        operand.values.push_back(std::move(*value));
        return operand;
    }
    for (antlr4::tree::ParseTree* child : context->children) {
        if (child != nullptr && child->getText() == "[") {
            ++operand.depth;
        }
    }
    bool negated = false;
    bool scale = false;
    for (antlr4::tree::ParseTree* child : context->asmAddress()->children) {
        auto* const value = dynamic_cast<ptasmMachineParser::AsmValueContext*>(child);
        if (value == nullptr) {
            std::string const text = child == nullptr ? std::string() : child->getText();
            negated = text == "-";
            scale = text == "*";
            continue;
        }
        std::optional<ExpansionValue> read = expansionValueOf(value, error);
        if (!read) {
            return std::nullopt;
        }
        read->negated = negated;
        read->scale = scale;
        operand.values.push_back(std::move(*read));
        negated = false;
        scale = false;
    }
    return operand;
}

} // namespace

namespace {
std::optional<PatternSyntax> parsePatternOnce(std::string_view text, std::string& error);
} // namespace

std::optional<std::vector<ExpansionLine>> parseExpansion(std::string_view text, std::string& error) {
    Parse parse(text);
    ptasmMachineParser::ExpansionContext* tree = parse.rules().expansion();
    if (!parse.error().empty()) {
        error = parse.error();
        return std::nullopt;
    }
    std::vector<ExpansionLine> lines;
    for (ptasmMachineParser::AsmInstructionContext* instruction : tree->asmInstruction()) {
        ExpansionLine line;
        if (instruction->NUMBER() != nullptr) {
            line.label = instruction->NUMBER()->getText();
        }
        line.mnemonic = instruction->mnemonic()->getText();
        for (ptasmMachineParser::AsmOperandContext* operand : instruction->asmOperand()) {
            std::optional<ExpansionOperand> read = expansionOperandOf(operand, error);
            if (!read) {
                return std::nullopt;
            }
            line.operands.push_back(std::move(*read));
        }
        antlr4::misc::Interval const span(instruction->getStart()->getStartIndex(),
                                          instruction->getStop()->getStopIndex());
        line.text = instruction->getStart()->getInputStream()->getText(span);
        lines.push_back(std::move(line));
    }
    return lines;
}

std::optional<PatternSyntax> parsePattern(std::string_view text, std::string& error) {
    // A machine file repeats its patterns across forms (AMD64.json's
    // thousands share a few hundred), and a parse depends on the text alone.
    struct Parsed {
        std::optional<PatternSyntax> pattern;
        std::string error;
    };
    thread_local std::map<std::string, Parsed, std::less<>> cache;
    if (auto const found = cache.find(text); found != cache.end()) {
        error = found->second.error;
        return found->second.pattern;
    }
    std::string fresh;
    std::optional<PatternSyntax> pattern = parsePatternOnce(text, fresh);
    cache.emplace(std::string(text), Parsed{.pattern = pattern, .error = fresh});
    error = fresh;
    return pattern;
}

namespace {

std::optional<PatternSyntax> parsePatternOnce(std::string_view text, std::string& error) {
    Parse parse(text);
    ptasmMachineParser::OperandPatternContext* tree = parse.rules().operandPattern();
    if (!parse.error().empty()) {
        error = parse.error();
        return std::nullopt;
    }
    PatternSyntax pattern;
    for (ptasmMachineParser::PatternOperandContext* operand : tree->patternOperand()) {
        pattern.push_back(operandOf(operand));
    }
    return pattern;
}

} // namespace

std::string patternText(const PatternSyntax& pattern) {
    std::string text;
    for (const PatternOperand& operand : pattern) {
        if (!text.empty()) {
            text += ", ";
        }
        if (!operand.name.empty()) {
            text += operand.name + ":";
        }
        text += std::string(static_cast<size_t>(operand.depth), '[');
        for (size_t index = 0; index < operand.words.size(); ++index) {
            if (index > 0) {
                text += operand.words[index].scale ? " * " : " + ";
            }
            text += wordText(operand.words[index]);
        }
        text += std::string(static_cast<size_t>(operand.depth), ']');
        if (operand.width != 0) {
            text += ":" + std::to_string(operand.width);
        }
    }
    return text;
}

std::optional<std::string> canonicalPattern(std::string_view text, std::string& error) {
    std::optional<PatternSyntax> const pattern = parsePattern(text, error);
    if (!pattern) {
        return std::nullopt;
    }
    return patternText(*pattern);
}

std::optional<std::vector<SemNode>> parseSemantics(std::string_view text, std::string& error) {
    Parse parse(text);
    ptasmMachineParser::SemanticsContext* tree = parse.rules().semantics();
    if (!parse.error().empty()) {
        error = parse.error();
        return std::nullopt;
    }
    std::vector<SemNode> statements;
    for (ptasmMachineParser::StatementContext* statement : tree->statement()) {
        std::optional<SemNode> call = callOf(statement->call(), error);
        if (!call) {
            return std::nullopt;
        }
        statements.push_back(std::move(*call));
    }
    return statements;
}

bool checkMachineString(MachineLanguage language, std::string_view text, std::string& error) {
    Parse parse(text);
    switch (language) {
        case MachineLanguage::operandPattern:
            parse.rules().operandPattern();
            break;
        case MachineLanguage::semantics:
            parse.rules().semantics();
            break;
        case MachineLanguage::condition:
            parse.rules().condition();
            break;
        case MachineLanguage::expansion:
            parse.rules().expansion();
            break;
    }
    error = parse.error();
    return error.empty();
}

} // namespace ptasm
