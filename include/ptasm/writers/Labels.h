#pragma once

#include <string>

namespace ptasm {

/// An assembler-local label, `.L...`: kept out of the symbol table unless a
/// relocation needs it, as llvm-mc does.
[[nodiscard]] inline bool isAssemblerLocal(const std::string& name) { return name.starts_with(".L"); }

/// A label ptasm made, no source's (a numbered label's ".L1@2", a "becomes"
/// step's): shown as llvm-mc names its own, .Ltmp0 on.
[[nodiscard]] inline bool isHiddenLabel(const std::string& name) {
    return isAssemblerLocal(name) && name.find('@') != std::string::npos;
}

} // namespace ptasm
