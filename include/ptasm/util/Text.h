#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ptasm {

/// `text` in capitals.
[[nodiscard]] std::string upper(std::string_view text);

/// `text` in lower case.
[[nodiscard]] std::string lower(std::string_view text);

/// `value` as C and the linkers write it: "0x" and lower-case hex digits.
[[nodiscard]] std::string hex(uint64_t value);

/// `name` as a C identifier: each character but a letter or digit made '_'.
[[nodiscard]] std::string ident(std::string_view name);

/// `text` with each marker "@KEY@" (KEY capitals, digits and '_', from a
/// capital) replaced by `values`' KEY, in one pass: a value is never filled
/// in turn, so the result doesn't depend on the keys' order. A marker no
/// value names is left as written, for leftoverMarkers to find.
[[nodiscard]] std::string fill(std::string_view text, const std::map<std::string, std::string>& values);

/// Each marker "@KEY@" in `text`, as fill reads them, in the order written.
[[nodiscard]] std::vector<std::string> leftoverMarkers(std::string_view text);

} // namespace ptasm
