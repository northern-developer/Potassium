#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"

namespace ptsim {

/// QEMU's decodetree description of the instruction set, by file name: one
/// file per instruction width, the widest as insns.decode and any other as
/// insns<width>.decode. One pattern per instruction, from its forms' fields,
/// fixed values and reserved bits; patterns that overlap are grouped, the
/// more specific first. `source` names the machine file in the header. Each
/// reason a file can't be written goes to `problems`; with any, the text is
/// incomplete.
[[nodiscard]] std::map<std::string, std::string> decodeTrees(const LoadedCpu& cpu, const std::string& source,
                                                             Problems& problems);

/// An instruction as the decoder has it: its pattern's name, and the form
/// whose fields (and so whose semantics) the pattern carries.
struct DecodedInstruction {
    std::string pattern; ///< as insns.decode names it: `l_add`
    std::string mnemonic; ///< as the machine file names it: `l.add`
    ptasm::Form form; ///< the form the pattern was written from
    const ptasm::Encoding* encoding; ///< that form's encoding, in the loaded CPU
    int width; ///< this instruction's width in bits
    std::set<std::string> nonzero; ///< operand fields whose 0 is reserved
    uint32_t fixedMask; ///< the bits the pattern fixes
    uint32_t fixedValue; ///< and their values
};

/// Each instruction the decoder has, in insns.decode's order, with the
/// same problems decodeTree reports.
[[nodiscard]] std::vector<DecodedInstruction> decodedInstructions(const LoadedCpu& cpu,
                                                                  Problems& problems);

} // namespace ptsim
