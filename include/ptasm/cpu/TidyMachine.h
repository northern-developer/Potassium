#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/// A machine file's text as `ptasm --tidy-machine` prints it (plan
/// 0.2:E5.A8): every operand pattern in its standard spelling (the one the
/// loader's "spelled untidily" warning names), keys in the order written,
/// and each value on one line when that fits 100 columns, else one member
/// per line. Only this file: its includes are neither read nor merged. A
/// pattern that doesn't parse is left as written, for the loader to report.
/// Nothing, with `error` saying why, when `text` isn't JSON.
std::optional<std::string> tidyMachine(std::string_view text, std::string& error);

namespace ptasm {

enum class FileKind : std::uint8_t;

/// A format file's text as `ptasm --tidy-machine`, `--tidy-system` and
/// `--tidy-board` print it (plan 0.3:E18.T62): at schema version 2, a file at
/// version 1 rewritten (ptasm::upgraded), then laid out as tidyMachine lays
/// out a machine file, a machine file's patterns tidied too. `kind` is the
/// option's: a board's also takes the device catalogue. Nothing, with `error`
/// saying why, when `text` isn't JSON or is another kind's file.
std::optional<std::string> tidyFile(std::string_view text, FileKind kind, std::string& error);

} // namespace ptasm
