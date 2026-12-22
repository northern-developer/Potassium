#include "ptasm/util/Text.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ptasm {

std::string upper(std::string_view text) {
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char letter) { return std::toupper(letter); });
    return result;
}

std::string lower(std::string_view text) {
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char letter) { return std::tolower(letter); });
    return result;
}

std::string hex(uint64_t value) { return std::format("0x{:x}", value); }

std::string ident(std::string_view name) {
    std::string text;
    for (char const letter : name) {
        text += std::isalnum(static_cast<unsigned char>(letter)) != 0 ? letter : '_';
    }
    return text;
}

namespace {

bool isKeyStart(char letter) { return letter >= 'A' && letter <= 'Z'; }
bool isKeyPart(char letter) { return isKeyStart(letter) || (letter >= '0' && letter <= '9') || letter == '_'; }

// The marker's key starting at `pos`, an '@': its length, or 0 when no
// marker starts there.
std::size_t keyLength(std::string_view text, std::size_t pos) {
    std::size_t end = pos + 1;
    if (end >= text.size() || !isKeyStart(text[end])) {
        return 0;
    }
    while (end < text.size() && isKeyPart(text[end])) {
        ++end;
    }
    return end < text.size() && text[end] == '@' ? end - pos - 1 : 0;
}

} // namespace

std::string fill(std::string_view text, const std::map<std::string, std::string>& values) {
    std::string result;
    result.reserve(text.size());
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t const length = text[pos] == '@' ? keyLength(text, pos) : 0;
        auto const value = length == 0 ? values.end() : values.find(std::string(text.substr(pos + 1, length)));
        if (value == values.end()) {
            result += text[pos++];
            continue;
        }
        result += value->second;
        pos += length + 2;
    }
    return result;
}

std::vector<std::string> leftoverMarkers(std::string_view text) {
    std::vector<std::string> markers;
    for (std::size_t pos = text.find('@'); pos != std::string_view::npos; pos = text.find('@', pos + 1)) {
        if (std::size_t const length = keyLength(text, pos); length != 0) {
            markers.emplace_back(text.substr(pos, length + 2));
            pos += length + 1;
        }
    }
    return markers;
}

} // namespace ptasm
