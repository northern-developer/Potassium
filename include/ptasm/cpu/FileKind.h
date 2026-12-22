#pragma once

// Each format file's "kind" and "schemaVersion" (plan 0.3:E18.T62's F4):
// checked before anything else in it, and a version-1 file rewritten.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace ptasm {

/// The format files, by their "kind".
enum class FileKind : std::uint8_t { machine, system, board, devices, settings };

/// The schema version this ptasm reads and writes, in every format file.
constexpr int kSchemaVersion = 2;

/// `kind` as its "kind" says it: "machine", "system", ...
[[nodiscard]] std::string_view kindName(FileKind kind);

/// `kind` as a message names it: "machine file", "device catalogue", ...
[[nodiscard]] std::string kindTitle(FileKind kind);

/// What is wrong with `file`'s "kind" and "schemaVersion", read as a file of
/// `kind`: written at version 1 (a "format" key, or a key version 2 renamed:
/// the system file's "cpu", the board's "processor"), of another kind, or at a
/// later version. Nothing when they are right, or not there.
[[nodiscard]] std::optional<std::string> versionProblem(const nlohmann::json& file, FileKind kind);

/// The kind `file` is: its "kind", or, at version 1, the keys only that kind
/// has. Nothing when neither says.
[[nodiscard]] std::optional<FileKind> kindOf(const nlohmann::ordered_json& file);

/// `file`, a file of `kind` at version 1 or 2, at version 2: "kind" and
/// "schemaVersion" for "format", and each renamed key in its new spelling,
/// in the place of the old. A file already at 2 comes back the same.
[[nodiscard]] nlohmann::ordered_json upgraded(const nlohmann::ordered_json& file, FileKind kind);

} // namespace ptasm
