#pragma once

#include <string>

namespace ptsim {

/// The names an emulator's TCG goes by, where QEMU's and tlib's (Renode's
/// translation library) differ. The instructions' bodies are written once,
/// through these; the frame around them is each emulator's own.
struct Emulator {
    std::string constantFn; ///< the constructor of a constant value: `tcg_constant_i32`
    std::string tempFn; ///< the constructor of a temporary: `tcg_temp_new_i32`; tlib's plain ones die at a branch, so its are local
    std::string env; ///< the CPU state's pointer in generated code: `tcg_env`
    std::string globalBase; ///< what a TCG global is kept relative to: `tcg_env`
    std::string labelType; ///< a label's type in generated code, with the space before its name: `TCGLabel *`
    std::string blockExit; ///< the statement that ends a block by looking up the next one
    std::string fetchWord; ///< fetching a 32-bit instruction, with "{order}" for MO_LE or MO_BE
    std::string fetchHalf; ///< fetching a 16-bit one
    std::string freeFn; ///< the call that releases a temporary; empty when the emulator frees them itself

    /// Whether this is tlib's: it frees its temporaries, and its constants are some.
    [[nodiscard]] bool tlib() const { return !freeFn.empty(); }

    /// A constant's expression.
    [[nodiscard]] std::string constant(const std::string& value) const { return constantFn + "(" + value + ")"; }

    /// The statement releasing `temporary` after its last use; empty when the emulator does it.
    [[nodiscard]] std::string release(const std::string& temporary) const {
        return freeFn.empty() ? std::string() : freeFn + "(" + temporary + ");";
    }

    /// The fetch of an instruction of `bits` (16 or 32) at `ctx->pc`.
    [[nodiscard]] std::string fetch(int bits, bool bigEndian) const;
};

/// QEMU's names, the only ones `ptsim qemu` writes.
[[nodiscard]] const Emulator& qemuNames();

/// tlib's names, as Renode 1.17.0's library has them, the ones `ptsim renode` writes.
[[nodiscard]] const Emulator& tlibNames();

} // namespace ptsim
