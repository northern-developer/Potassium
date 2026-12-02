#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/MachineGrammar.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <exception>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ptasm {

namespace {

std::string_view wordName(Word word) {
    switch (word) {
        case Word::reg: return "reg";
        case Word::imm: return "imm";
        case Word::local: return "local";
        case Word::reloc: return "reloc";
        case Word::pc: return "pc";
        case Word::scale: return "imm";
    }
    return "";
}

std::optional<Word> baseWordOf(std::string_view name) {
    if (name == "reg") {
        return Word::reg;
    }
    if (name == "imm") {
        return Word::imm;
    }
    if (name == "local") {
        return Word::local;
    }
    if (name == "reloc") {
        return Word::reloc;
    }
    if (name == "pc") {
        return Word::pc;
    }
    return std::nullopt;
}

// A word, with its width: "reg32".
std::optional<std::pair<Word, int>> wordOf(const std::string& name) {
    if (name.find('=') != std::string::npos) {
        return std::nullopt; // a value word: valueWordOf
    }
    std::optional<Word> const word = baseWordOf(withoutWidth(name));
    if (!word) {
        return std::nullopt;
    }
    return std::pair{*word, widthOf(name)};
}

// "imm=1": a number word taking that constant only.
std::optional<int64_t> valueWordOf(const std::string& name) {
    size_t const equals = name.find('=');
    if (equals == std::string::npos || baseWordOf(name.substr(0, equals)) != Word::imm) {
        return std::nullopt;
    }
    try {
        size_t used = 0;
        int64_t const value = std::stoll(name.substr(equals + 1), &used, 0);
        return used == name.size() - equals - 1 ? std::optional<int64_t>(value) : std::nullopt;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

bool isNumber(Word word) {
    return word == Word::imm || word == Word::local || word == Word::reloc;
}

// One operand of a parsed pattern as a mode: each word a single known
// word (no alternatives, no operand set), a scale only of `imm`, an
// address part wrapping exactly one number word, once per operand.
// One written word: its word and width, the register it names (""),
// and the constant it takes (none).
struct ReadWord {
    Word word = Word::imm;
    int bits = 0;
    std::string named;
    std::optional<int64_t> value;
    std::string space;
};

std::optional<ReadWord> readWord(const PatternWord& written, const std::set<std::string>& spaces) {
    if (written.names.size() != 1 || !written.more.empty()) {
        return std::nullopt;
    }
    const std::string& name = written.names.front();
    ReadWord read;
    if (std::optional<std::pair<Word, int>> const word = wordOf(name)) {
        read.word = word->first;
        read.bits = word->second;
    } else if (std::optional<int64_t> const value = valueWordOf(name)) {
        read.value = value;
    } else if (written.part.empty() && !written.scale && spaces.contains(name)) {
        read.space = name; // a number, written as a register of this space (plan 0.2:E1.A5)
    } else if (written.part.empty() && !written.scale) {
        // Any other name is a register's (plan 0.2:E1.A2); the loader
        // checks it is in the register list.
        read.word = Word::reg;
        read.named = name;
        std::ranges::transform(read.named, read.named.begin(), [](unsigned char letter) { return std::tolower(letter); });
    } else {
        return std::nullopt;
    }
    if ((written.scale && read.word != Word::imm) || (read.bits != 0 && read.word == Word::pc)) {
        return std::nullopt;
    }
    return read;
}

std::optional<Mode> modeOf(const PatternOperand& operand, const std::set<std::string>& spaces) {
    if (!operand.name.empty()) {
        return std::nullopt; // "rd:reg" names a pseudo-instruction's operand; it isn't a form
    }
    Mode mode{.depth = operand.depth, .width = operand.width};
    for (const PatternWord& written : operand.words) {
        std::optional<ReadWord> const read = readWord(written, spaces);
        if (!read) {
            return std::nullopt;
        }
        std::optional<Word> const word = read->word;
        mode.bits.push_back(read->bits);
        mode.named.push_back(read->named);
        mode.values.push_back(read->value);
        mode.spaces.push_back(read->space);
        if (!written.part.empty()) {
            if (!mode.part.empty() || !isNumber(*word)) {
                return std::nullopt;
            }
            for (char const character : written.part) {
                mode.part += static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            }
        }
        mode.words.push_back(written.scale ? Word::scale : *word);
    }
    if (std::ranges::all_of(mode.bits, [](int bits) { return bits == 0; })) {
        mode.bits.clear();
    }
    if (std::ranges::all_of(mode.named, [](const std::string& name) { return name.empty(); })) {
        mode.named.clear();
    }
    if (std::ranges::none_of(mode.values, [](const std::optional<int64_t>& value) { return value.has_value(); })) {
        mode.values.clear();
    }
    if (std::ranges::all_of(mode.spaces, [](const std::string& space) { return space.empty(); })) {
        mode.spaces.clear();
    }
    return mode;
}

} // namespace

std::optional<Form> parseForm(std::string_view text, const std::set<std::string>& spaces) {
    std::string error;
    std::optional<PatternSyntax> const pattern = parsePattern(text, error);
    if (!pattern) {
        return std::nullopt;
    }
    Form form;
    for (const PatternOperand& operand : *pattern) {
        std::optional<Mode> const mode = modeOf(operand, spaces);
        if (!mode) {
            return std::nullopt;
        }
        form.push_back(*mode);
    }
    return form;
}

std::string modeText(const Mode& mode) {
    std::string text(static_cast<size_t>(mode.depth), '[');
    for (size_t i = 0; i < mode.words.size(); ++i) {
        if (mode.words[i] == Word::scale) {
            text += " * ";
        } else if (i > 0) {
            text += " + ";
        }
        std::string word = spaceOf(mode, i);
        if (word.empty()) {
            word = namedOf(mode, i).empty() ? std::string(wordName(mode.words[i])) : namedOf(mode, i);
        }
        if (bitsOf(mode, i) != 0) {
            word += std::to_string(bitsOf(mode, i));
        }
        if (std::optional<int64_t> const value = valueOf(mode, i)) {
            word += "=" + std::to_string(*value);
        }
        bool const wrapped = !mode.part.empty() && isNumber(mode.words[i]);
        text += wrapped ? mode.part + "(" + word + ")" : word;
    }
    text += std::string(static_cast<size_t>(mode.depth), ']');
    return mode.width != 0 ? text + ":" + std::to_string(mode.width) : text;
}

std::string formText(const Form& form) {
    std::string text;
    for (const Mode& mode : form) {
        text += (text.empty() ? "" : ", ") + modeText(mode);
    }
    return text;
}

std::string withoutWidth(const std::string& word) {
    size_t const digits = word.find_last_not_of("0123456789");
    return digits == std::string::npos ? word : word.substr(0, digits + 1);
}

int widthOf(const std::string& word) {
    std::string const base = withoutWidth(word);
    constexpr size_t kMostDigits = 4;
    if (base.size() == word.size() || word.size() - base.size() > kMostDigits) {
        return 0;
    }
    return std::stoi(word.substr(base.size()));
}

Form replaceWord(Form form, Word from, Word to) {
    for (Mode& mode : form) {
        std::ranges::replace(mode.words, from, to);
    }
    return form;
}

} // namespace ptasm
