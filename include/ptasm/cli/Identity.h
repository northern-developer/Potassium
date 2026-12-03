#pragma once
#include <string>
#include <string_view>

#include "ptasm/cpu/Cpu.h"

// ptasm's identity in its output (plan 0.2:E14.A6): the ptasm that made it
// and the machine it was made for, as
//   ptasm 0.2.5 (g6b626a0c1d2e); machine RV32I (model zicsr) sha256:3f9a1c2e5b7d9f01
// The commit is the source tree's when ptasm was configured, "unknown"
// outside git. The hash is of the machine as loaded, its includes merged and
// its model applied: the first 16 hex digits of `--dump-machine`'s output's
// SHA-256. The model is named when the file has models.
std::string identity(const LoadedCpu& loaded);

// The SHA-256 of `data`, as 64 lower-case hex digits.
std::string sha256Hex(std::string_view data);
