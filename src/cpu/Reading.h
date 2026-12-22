#pragma once

// What the format files' readers share (the system file, the board file,
// the device catalogue): libptasm's own, not part of its interface.

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "ptasm/cpu/Problems.h"

namespace ptasm {

/// A problem for each of `object`'s keys not in `known`, as "CONTEXT: unknown key "K"".
void unknownKeys(const nlohmann::json& object, const std::set<std::string>& known, const std::string& context,
                 Problems& problems);

/// `parts` as a JSON pointer, each escaped: {"registers", "SR"} -> "/registers/SR".
[[nodiscard]] std::string pointer(std::initializer_list<std::string> parts);

/// A whole number from 0, written as one or as a string: "0x100", "256", or a
/// size in decimal, "64K", "128M", "1G". Every format file writes numbers so.
[[nodiscard]] std::optional<uint64_t> amountOf(const nlohmann::json& value);

/// `object`'s `key`, read as amountOf does; nothing when it isn't there.
[[nodiscard]] std::optional<uint64_t> amountAt(const nlohmann::json& object, const std::string& key);

/// amountOf, when the number fits an int64_t.
[[nodiscard]] std::optional<int64_t> numberOf(const nlohmann::json& value);

/// `object`'s `key`, read as numberOf does; nothing when it isn't there.
[[nodiscard]] std::optional<int64_t> numberAt(const nlohmann::json& object, const std::string& key);

} // namespace ptasm
