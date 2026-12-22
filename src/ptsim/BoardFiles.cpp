// QEMU's board for the target, from a board file, built from QEMU's own
// devices, and the target's configuration files.

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/BoardFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

constexpr int kUartDivisor = 16; // a 16550's baud rate is its clock over 16

// One device of the board as QEMU's model of its type: the C statement
// that makes it, the header it needs, and the Kconfig symbol it selects.
struct DeviceModel {
    std::string code;
    std::string header;
    std::string config;
};

std::optional<DeviceModel> deviceModel(const std::string& name, const ptasm::BoardDevice& device,
                                       const ptasm::Board& board, bool bigEndian, const std::string& irq) {
    bool const big = device.byteOrder.empty() ? bigEndian : device.byteOrder == "big";
    if (device.type == "ns16550a") {
        auto const clock = device.props.find("clockHz");
        uint64_t const baud = clock == device.props.end() ? 0 : static_cast<uint64_t>(clock->second) / kUartDivisor;
        int const shift = std::countr_zero(static_cast<unsigned>(device.scale));
        return DeviceModel{.code = "serial_mm_init(sysmem, " + hex(device.base) + ", " + std::to_string(shift) +
                                   ", " + irq + ", " + std::to_string(baud) + ", " +
                                   (board.console == name ? "serial_hd(0)" : "NULL") + ", " +
                                   (big ? "DEVICE_BIG_ENDIAN" : "DEVICE_LITTLE_ENDIAN") + ");",
                           .header = "hw/char/serial-mm.h",
                           .config = "SERIAL_MM"};
    }
    if (device.type == "sifive_test") {
        return DeviceModel{.code = "sifive_test_create(" + hex(device.base) + ");",
                           .header = "hw/misc/sifive_test.h",
                           .config = "SIFIVE_TEST"};
    }
    return std::nullopt;
}

// A board's interrupt line: an input of the CPU, by name, or a line of a
// device made before (`dev_<name>`).
std::string irqTo(const QemuTarget& target, const ptasm::BoardIrq& irq, const std::set<std::string>& made,
                  Problems& problems) {
    int const line = irq.line.value_or(0);
    if (irq.to.starts_with("cpu.")) {
        std::string const input = irq.to.substr(4);
        bool const connectable = target.system && target.system->interrupts.contains(input) &&
                                 !target.system->interrupts.at(input).timer;
        if (!connectable) {
            problems.emplace_back(InFile::board, "the board's '" + irq.to + "': the CPU has no such line to connect");
            return "NULL";
        }
        return "qdev_get_gpio_in_named(DEVICE(cpu), \"" + input + "\", " + std::to_string(line) + ")";
    }
    if (!made.contains(irq.to)) {
        problems.emplace_back(InFile::board, "the board's interrupt to '" + irq.to + "': ptsim makes no such device before it");
        return "NULL";
    }
    return "qdev_get_gpio_in(dev_" + ident(irq.to) + ", " + std::to_string(line) + ")";
}

// "timebaseHz" as QEMU spells a property: "timebase-hz".
std::string propertyName(const std::string& name) {
    std::string text;
    for (char const letter : name) {
        if (std::isupper(static_cast<unsigned char>(letter)) != 0) {
            text += '-';
            text += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        } else {
            text += letter;
        }
    }
    return text;
}

// One of ptsim's own devices, made, mapped and connected.
std::string ownDeviceCode(const QemuTarget& target, const std::string& name, const ptasm::BoardDevice& device,
                          const OwnDevice& model, const std::set<std::string>& made,
                          Problems& problems) {
    std::string const var = "dev_" + ident(name);
    std::ostringstream code;
    code << "    DeviceState *" << var << " = qdev_new(\"" << model.type << "\");\n"
         << "    qdev_prop_set_uint64(" << var << ", \"size\", " << hex(device.size) << ");\n";
    for (const auto& [prop, value] : device.props) {
        code << "    qdev_prop_set_uint32(" << var << ", \"" << propertyName(prop) << "\", " << value << ");\n";
    }
    code << "    sysbus_realize_and_unref(SYS_BUS_DEVICE(" << var << "), &error_fatal);\n"
         << "    sysbus_mmio_map(SYS_BUS_DEVICE(" << var << "), 0, " << hex(device.base) << ");\n";
    for (const auto& [output, irq] : device.irq) {
        code << "    qdev_connect_gpio_out_named(" << var << ", \"" << output << "\", 0, "
             << irqTo(target, irq, made, problems) << ");\n";
    }
    return code.str();
}

} // namespace

std::map<std::string, std::string> configFiles(const QemuTarget& target) {
    std::string mak = fileHeader(target, "QEMU's configuration of the target's system emulator", "#");
    mak += "TARGET_ARCH=" + target.name + "\n";
    if (target.bigEndian) {
        mak += "TARGET_BIG_ENDIAN=y\n";
    }
    if (!target.gdbFeature.empty()) {
        mak += "TARGET_XML_FILES= " + target.name + "-core.xml\n";
    }
    mak += "TARGET_LONG_BITS=" + std::to_string(target.regBits) + "\n" +
           "TARGET_NOT_USING_LEGACY_LDST_PHYS_API=y\n"
           "TARGET_NOT_USING_LEGACY_NATIVE_ENDIAN_API=y\n";
    return {{"configs/target.mak", mak},
            {"configs/devices.mak", fileHeader(target, "QEMU's default devices for the target, each board chosen by its Kconfig", "#")}};
}

namespace {

// The board's CPU, given its properties first: the timer's clock, and the
// reset address where the system file leaves it to the board (plan
// 0.3:E18.T64).
std::string cpuCode(const QemuTarget& target, const ptasm::Board& board, const std::string& boardName,
                    std::set<std::string>& headers, Problems& problems) {
    bool const timer = target.system && std::ranges::any_of(target.system->interrupts, [](const auto& item) {
                           return item.second.timer.has_value();
                       });
    std::ostringstream properties;
    if (timer && board.clockHz) {
        properties << "    qdev_prop_set_uint32(DEVICE(cpu), \"clock-hz\", " << *board.clockHz
                   << "); /* the timer's clock */\n";
    } else if (timer) {
        problems.emplace_back(InFile::board, "board '" + boardName + R"(': the CPU's timer needs the board's "clockHz")");
    }
    if (board.reset) {
        properties << "    qdev_prop_set_uint32(DEVICE(cpu), \"reset-pc\", " << hex(*board.reset)
                   << "); /* the board's reset address */\n";
    }
    if (properties.str().empty()) {
        return "    CPUState *cpu = cpu_create(machine->cpu_type);\n";
    }
    headers.insert("hw/core/qdev-properties.h");
    return "    CPUState *cpu = CPU(object_new(machine->cpu_type));\n\n" + properties.str() +
           "    qdev_realize(DEVICE(cpu), NULL, &error_fatal);\n";
}

} // namespace

std::map<std::string, std::string> boardFiles(const QemuTarget& target, const ptasm::BoardFiles& files,
                                              Problems& problems) {
    const ptasm::Board& board = files.board;
    std::string const name = std::filesystem::path(files.path).filename().string();
    std::string const boardName = name.substr(0, name.find(".board.json"));
    std::string const cName = ident(boardName);
    std::string const symbol = target.upper + "_" + upper(cName);
    std::set<std::string> headers = {"qemu/osdep.h", "qapi/error.h", "hw/core/boards.h", "system/address-spaces.h",
                                     "system/system.h"};
    std::set<std::string> configs;
    std::ostringstream body;
    std::map<std::string, std::string> ownFiles;
    for (const auto& [region, memory] : board.memory) {
        body << "\n    /* " << region << ": " << memory.kind << " */\n"
             << "    MemoryRegion *" << ident(region) << " = g_new(MemoryRegion, 1);\n"
             << "    memory_region_init_" << (memory.kind == "ram" ? "ram" : "rom") << "(" << ident(region) << ", NULL, \""
             << boardName << "." << region << "\", " << hex(memory.size) << ", &error_fatal);\n"
             << "    memory_region_add_subregion(sysmem, " << hex(memory.base) << ", " << ident(region) << ");\n";
    }
    // A device receiving lines first, so a device sending to it finds it.
    std::vector<std::pair<std::string, const ptasm::BoardDevice*>> order;
    order.reserve(board.devices.size());
    for (const auto& [device, instance] : board.devices) {
        order.emplace_back(device, &instance);
    }
    std::ranges::stable_sort(order, [&](const auto& left, const auto& right) {
        auto const receives = [&](const ptasm::BoardDevice* device) {
            auto const type = files.catalogue.types.find(device->type);
            return type != files.catalogue.types.end() && type->second.lines > 0;
        };
        return receives(left.second) && !receives(right.second);
    });
    std::set<std::string> made;
    for (const auto& [device, listed] : order) {
        const ptasm::BoardDevice& instance = *listed;
        bool const big = instance.byteOrder.empty() ? target.bigEndian : instance.byteOrder == "big";
        auto const type = files.catalogue.types.find(instance.type);
        std::optional<OwnDevice> own;
        if (type != files.catalogue.types.end()) {
            own = ownDevice(target, instance.type, type->second, big, problems);
        }
        if (own) {
            body << "\n    /* " << device << ": " << instance.type << ", ptsim's own */\n"
                 << ownDeviceCode(target, device, instance, *own, made, problems);
            ownFiles[own->file] = own->source;
            headers.insert("hw/core/sysbus.h");
            headers.insert("hw/core/qdev-properties.h");
            made.insert(device);
            continue;
        }
        std::string irq = "NULL";
        if (instance.irq.size() == 1) {
            irq = irqTo(target, instance.irq.begin()->second, made, problems);
        } else if (instance.irq.size() > 1) {
            std::string problem = "board '" + boardName + "' device '";
            problem += device;
            problem += "': ptsim connects one output of QEMU's model";
            problems.emplace_back(InFile::board, std::move(problem));
        }
        std::optional<DeviceModel> const model = deviceModel(device, instance, board, target.bigEndian, irq);
        if (!model) {
            std::string problem = "board '" + boardName + "' device '";
            problem += device;
            problem += "': ptsim has no QEMU model for type '";
            problem += instance.type;
            problem += "'";
            problems.emplace_back(InFile::board, std::move(problem));
            continue;
        }
        body << "\n    /* " << device << ": " << instance.type << " */\n"
             << "    " << model->code << '\n';
        headers.insert(model->header);
        configs.insert(model->config);
        made.insert(device);
    }
    std::string const cpu = cpuCode(target, board, boardName, headers, problems);

    std::ostringstream source;
    source << "/*\n" << fileHeader(target, "The " + boardName + " board", " *") << " */\n\n";
    source << "#include \"qemu/osdep.h\"\n";
    for (const std::string& header : headers) {
        if (header != "qemu/osdep.h") {
            source << "#include \"" << header << "\"\n";
        }
    }
    source << "#include \"target/" << target.name << "/cpu.h\"\n\n"
           << "static void " << cName << "_init(MachineState *machine)\n{\n"
           << "    MemoryRegion *sysmem = get_system_memory();\n"
           << cpu
           << body.str() << "}\n\n"
           << "static void " << cName << "_machine_init(MachineClass *mc)\n{\n"
           << "    mc->desc = \"" << boardName << ", from " << name << "\";\n"
           << "    mc->init = " << cName << "_init;\n"
           << "    mc->default_cpu_type = " << target.upper << "_CPU_TYPE_NAME(\"any\");\n"
           << "    mc->is_default = true;\n}\n\n"
           << "DEFINE_MACHINE(\"" << boardName << "\", " << cName << "_machine_init)\n";

    std::string kconfig = fileHeader(target, "QEMU's configuration of the " + boardName + " board", "#") + "\nconfig " +
                          symbol + "\n    bool\n    default y\n    depends on " + target.upper + "\n";
    for (const std::string& config : configs) {
        kconfig += "    select " + config + "\n";
    }
    std::string sources = "'" + boardName + ".c'";
    std::map<std::string, std::string> result;
    for (const auto& [file, text] : ownFiles) {
        sources += ", '" + file + "'";
        result["board/" + file] = "/*\n" + fileHeader(target, "A device of the target's boards", " *") + " */\n" + text;
    }
    std::string const meson = fileHeader(target, "QEMU's build of the target's boards", "#") + "\n" + target.name +
                              "_hw_ss = ss.source_set()\n" + target.name + "_hw_ss.add(when: 'CONFIG_" + symbol +
                              "', if_true: files(" + sources + "))\n\nhw_arch += {'" + target.name + "': " +
                              target.name + "_hw_ss}\n";
    result["board/" + boardName + ".c"] = source.str();
    result["board/Kconfig"] = kconfig;
    result["board/meson.build"] = meson;
    return result;
}

} // namespace ptsim
