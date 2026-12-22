#include "Reading.h"
#include "ptasm/cpu/Problems.h"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <initializer_list>
#include <limits>
#include <optional>
#include <set>
#include <string>

namespace ptasm {

namespace {

constexpr uint64_t kKibi = 1024;

} // namespace

void unknownKeys(const nlohmann::json& object, const std::set<std::string>& known, const std::string& context,
                 Problems& problems) {
    for (const auto& [key, value] : object.items()) {
        if (!known.contains(key)) {
            problems.push_back(std::format("{}: unknown key \"{}\"", context, key));
        }
    }
}

std::string pointer(std::initializer_list<std::string> parts) {
    nlohmann::json::json_pointer path;
    for (const std::string& part : parts) {
        path /= part;
    }
    return path.to_string();
}

// A whole number from 0, written as one or as a string: "0x100", "256", or
// a size, "64K", "128M", "1G".
std::optional<uint64_t> amountOf(const nlohmann::json& value) {
    if (value.is_number_unsigned()) {
        return value.get<uint64_t>();
    }
    if (value.is_number_integer()) {
        return value.get<int64_t>() >= 0 ? std::optional(static_cast<uint64_t>(value.get<int64_t>())) : std::nullopt;
    }
    if (!value.is_string() || value.get<std::string>().empty()) {
        return std::nullopt;
    }
    std::string text = value.get<std::string>();
    uint64_t unit = 1;
    if (std::string const suffixes = "KMG"; suffixes.find(text.back()) != std::string::npos) {
        for (size_t power = 0; power <= suffixes.find(text.back()); ++power) {
            unit *= kKibi;
        }
        text.pop_back();
        if (text.starts_with("0x") || text.starts_with("0X")) {
            return std::nullopt; // a size is written in decimal
        }
    }
    try {
        size_t used = 0;
        constexpr int kAnyBase = 0;
        uint64_t const number = std::stoull(text, &used, kAnyBase);
        if (used != text.size() || text.starts_with('-') || number > UINT64_MAX / unit) {
            return std::nullopt;
        }
        return number * unit;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::optional<uint64_t> amountAt(const nlohmann::json& object, const std::string& key) {
    return object.contains(key) ? amountOf(object.at(key)) : std::nullopt;
}

std::optional<int64_t> numberOf(const nlohmann::json& value) {
    std::optional<uint64_t> const amount = amountOf(value);
    if (!amount || *amount > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
        return std::nullopt;
    }
    return static_cast<int64_t>(*amount);
}

std::optional<int64_t> numberAt(const nlohmann::json& object, const std::string& key) {
    return object.contains(key) ? numberOf(object.at(key)) : std::nullopt;
}

} // namespace ptasm
