#pragma once

#include <string>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"

namespace ptsim {

/// insns.decode, QEMU's decodetree description of the instruction set:
/// one pattern per instruction, from its forms' fields, fixed values and
/// reserved bits. `source` names the machine file in the header. Each
/// reason the file can't be written goes to `problems`; with any, the
/// text is incomplete.
[[nodiscard]] std::string decodeTree(const LoadedCpu& cpu, const std::string& source,
                                     Problems& problems);

/// An instruction as the decoder has it: its pattern's name, and the form
/// whose fields (and so whose semantics) the pattern carries.
struct DecodedInstruction {
    std::string pattern; ///< as insns.decode names it: `l_add`
    std::string mnemonic; ///< as the machine file names it: `l.add`
    ptasm::Form form; ///< the form the pattern was written from
    const ptasm::Encoding* encoding; ///< that form's encoding, in the loaded CPU
    int width; ///< the instructions' width in bits
};

/// Each instruction the decoder has, in insns.decode's order, with the
/// same problems decodeTree reports.
[[nodiscard]] std::vector<DecodedInstruction> decodedInstructions(const LoadedCpu& cpu,
                                                                  Problems& problems);

} // namespace ptsim
