#include "RenodePlatform.h"

#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/util/Text.h"

namespace ptbsp {

using ptasm::hex;

namespace {

// Renode's own CPU for a processor: its class and the `cpuType` it is given.
struct StockCpu {
    std::string cls;
    std::string cpuType;
};

// RV32I with the extensions its machine file's bare-metal model has: without
// zicsr and zifencei, Renode logs an error at each CSR instruction. M and C
// only when the board's model has them.
std::optional<StockCpu> stockCpu(const ptasm::BoardFiles& files) {
    if (files.board.processor == "RV32I") {
        const ptasm::InstructionSet& isa = files.cpu.cpu.isa();
        return StockCpu{.cls = "RiscV32",
                        .cpuType = std::format("rv32i{}{}_zicsr_zifencei", isa.hasMnemonic("MUL") ? "m" : "",
                                               isa.hasMnemonic("C.ADDI") ? "c" : "")};
    }
    return std::nullopt;
}

// A device's name in the problems: `device 'test' (type 'sifive_test')`.
std::string describe(const std::string& name, const ptasm::BoardDevice& device) {
    return std::format("device '{}' (type '{}')", name, device.type);
}

class Writer {
public:
    Writer(const ptasm::BoardFiles& files, std::vector<std::string>& problems) : files(&files), problems(&problems) {}

    // `$size`, `$lines` or `$<property>` for the device's own value; the
    // text as given otherwise.
    std::optional<std::string> value(const std::string& text, const std::string& name,
                                     const ptasm::BoardDevice& device) {
        if (!text.starts_with('$')) {
            return text;
        }
        std::string const key = text.substr(1);
        if (key == "size") {
            return hex(device.size);
        }
        if (key == "lines" && files->catalogue.types.at(device.type).lines > 0) {
            return std::to_string(files->catalogue.types.at(device.type).lines);
        }
        if (auto found = device.props.find(key); found != device.props.end()) {
            return std::to_string(found->second);
        }
        problems->push_back(std::format("{}: its \"renode\" entry uses '{}', which the device doesn't have",
                                       describe(name, device), text));
        return std::nullopt;
    }

    // The number the CPU input is taken with, in the system file.
    [[nodiscard]] std::optional<int> cpuInput(const std::string& input) const {
        auto found = files->system.interrupts.find(input);
        if (found == files->system.interrupts.end()) {
            return std::nullopt;
        }
        return found->second.number;
    }

    std::string connections(const std::string& name, const ptasm::BoardDevice& device,
                            const ptasm::RenodeDevice& entry) {
        std::string out;
        for (const std::string& output : files->catalogue.types.at(device.type).outputs) {
            auto wired = device.irq.find(output);
            if (wired == device.irq.end()) {
                continue;
            }
            auto source = entry.outputs.find(output);
            if (source == entry.outputs.end()) {
                problems->push_back(std::format("{}: output '{}' is wired but its \"renode\" entry has no connection for it",
                                               describe(name, device), output));
                continue;
            }
            std::string target = wired->second.to;
            if (target.starts_with("cpu.")) {
                std::optional<int> const number = cpuInput(target.substr(std::string("cpu.").size()));
                if (!number) {
                    problems->push_back(std::format("{}: '{}' is not a CPU input with an interrupt number in the system file",
                                                    describe(name, device), target));
                    continue;
                }
                target = std::format("cpu@{}", *number);
            } else if (wired->second.line) {
                target = std::format("{}@{}", target, *wired->second.line);
            }
            out += std::format("    {} -> {}\n", source->second, target);
        }
        return out;
    }

    // Each property, a multi-line one (a script) after the rest.
    std::string properties(const std::string& name, const ptasm::BoardDevice& device, const ptasm::RenodeDevice& entry) {
        std::string lines;
        std::string scripts;
        for (const auto& [key, text] : entry.props) {
            std::optional<std::string> const written = value(text, name, device);
            if (!written) {
                continue;
            }
            if (written->find('\n') != std::string::npos) {
                scripts += std::format("    {}: '''{}'''\n", key, *written);
            } else {
                lines += std::format("    {}: {}\n", key, *written);
            }
        }
        return lines + scripts;
    }

    std::string device(const std::string& name, const ptasm::BoardDevice& device) {
        const ptasm::DeviceType& type = files->catalogue.types.at(device.type);
        if (!type.renode) {
            problems->push_back(std::format("{} has no \"renode\" entry in the device catalogue",
                                           describe(name, device)));
            return {};
        }
        return std::format("{}: {} @ sysbus {}\n", name, type.renode->type, hex(device.base)) +
               connections(name, device, *type.renode) + properties(name, device, *type.renode) + "\n";
    }

private:
    const ptasm::BoardFiles* files;
    std::vector<std::string>* problems;
};

// The board's CLINT, where Renode's CPU takes its time from: the device
// whose catalogue type is `clint`.
std::optional<std::string> timeProvider(const ptasm::Board& board) {
    for (const auto& [name, device] : board.devices) {
        if (device.type == "clint") {
            return name;
        }
    }
    return std::nullopt;
}

std::string cpu(const ptasm::Board& board, const StockCpu& stock, const std::string& cpuClass) {
    std::string out = std::format("cpu: CPU.{} @ sysbus\n    cpuType: \"{}\"\n", cpuClass.empty() ? stock.cls : cpuClass,
                                  stock.cpuType);
    // The rest is the stock class's own: Renode refuses a property a class
    // doesn't have, and the class ptsim renode writes has none of them.
    if (!cpuClass.empty()) {
        return out;
    }
    out += "    privilegedArchitecture: PrivilegedArchitecture.Priv1_12\n";
    if (std::optional<std::string> const clint = timeProvider(board)) {
        out += std::format("    timeProvider: {}\n", *clint);
    }
    return out + "    hartId: 0\n";
}

} // namespace

std::string renodePlatform(const ptasm::BoardFiles& files, const std::string& cpuClass,
                           std::vector<std::string>& problems) {
    std::optional<StockCpu> const stock = stockCpu(files);
    if (!stock) {
        return {};
    }
    std::string out = std::format("// The Renode platform for {}, written by ptbsp; don't edit it.\n\n",
                                  std::filesystem::path(files.path).filename().string());
    for (const auto& [name, region] : files.board.memory) {
        out += std::format("{}: Memory.MappedMemory @ sysbus {}\n    size: {}\n\n", name, hex(region.base),
                           hex(region.size));
    }
    Writer writer(files, problems);
    for (const auto& [name, device] : files.board.devices) {
        out += writer.device(name, device);
    }
    return out + cpu(files.board, *stock, cpuClass);
}

} // namespace ptbsp
