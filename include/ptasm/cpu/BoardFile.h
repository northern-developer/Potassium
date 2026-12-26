#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/SystemFile.h"

/// The board layer (plan 0.3:E1.T3): a board file, `<board>.board.json`,
/// names its processor and gives its memory map and its devices, each an
/// instance of a type in the device catalogue, `devices.json` beside it.
/// Both hold facts only, in ptasm's own terms; each writer translates them
/// into its own (QEMU's devices, Renode's peripherals).
namespace ptasm {

/// A device register: where it is and how it is reached.
struct DeviceRegister {
	int64_t offset{}; ///< from the device's base, before the scale
	int bits{}; ///< 8, 16, 32 or 64
	std::string access; ///< "r", "w" or "rw"
	int count = 1; ///< an array of this many
	int64_t stride{}; ///< and the distance between them
	std::map<std::string, int64_t> values; ///< named values: what a write or a read means
	std::optional<int> exitShift; ///< a write of (status << exitShift) ends the run with that status
};

/// How Renode models a type of device (plan 0.3:E19.T86): the peripheral's
/// class, how each interrupt output is connected, and the properties it is
/// written with.
struct RenodeDevice {
	std::string type; ///< the peripheral's class, as `UART.NS16550`
	std::map<std::string, std::string> outputs; ///< by the type's output names: Renode's GPIO name, or its index
	std::map<std::string, std::string> props; ///< each property's value as written; `$size` and `$<property>` stand for the board's
};

/// A type of device in the catalogue.
struct DeviceType {
	std::string compatible; ///< its devicetree name, the one outside name it has
	uint64_t size{}; ///< the bytes it takes, by default
	int scale = 1; ///< the distance between registers one offset apart, by default
	std::map<std::string, DeviceRegister> registers; ///< by name
	std::vector<std::string> outputs; ///< its interrupt outputs, by name
	int lines{}; ///< the interrupt lines it receives: 0 for none
	std::map<std::string, int64_t> props; ///< each property's default
	std::optional<RenodeDevice> renode; ///< how Renode models it, if the catalogue says
};

/// The device catalogue, checked.
struct DeviceCatalogue {
	std::map<std::string, DeviceType> types; ///< by name
};

/// A region of the memory map.
struct BoardRegion {
	uint64_t base{}; ///< its first address
	uint64_t size{}; ///< its bytes, as the board is run
	std::string kind; ///< "ram", "rom" or "flash"
};

/// Where one interrupt output goes: a device, or one of the CPU's inputs.
struct BoardIrq {
	std::string to; ///< a device's name, or `cpu.<input>` (the system file's interrupts)
	std::optional<int> line; ///< the receiver's line, when it has lines
};

/// A device on the board: an instance of a catalogue type.
struct BoardDevice {
	std::string type; ///< the catalogue's
	uint64_t base{}; ///< its first address
	uint64_t size{}; ///< the type's, unless the board gives one
	int scale = 1; ///< the type's, unless the board gives one
	std::map<std::string, BoardIrq> irq; ///< by the type's output names
	std::map<std::string, int64_t> props; ///< the type's defaults, with the board's overrides
	std::string byteOrder; ///< the processor's, unless the board gives one
};

/// The board file, checked.
struct Board {
	std::string processor; ///< the machine file's name, as -m gives it
	std::string model; ///< a model of the machine file; empty for none
	int cpus = 1; ///< how many
	std::optional<uint64_t> clockHz; ///< the board's clock
	std::map<std::string, BoardRegion> memory; ///< by name
	std::map<std::string, BoardDevice> devices; ///< by name
	std::string console; ///< the device for text out
	std::string stop; ///< the device a run ends with
	std::string load; ///< the region a program is linked and loaded into
	std::optional<uint64_t> reset; ///< the CPU's reset address, where its system file gives none
};

/// The catalogue's path beside a board file: "machines/riscv-virt.board.json"
/// -> "machines/devices.json".
[[nodiscard]] std::string cataloguePathFor(const std::string& boardPath);

/// The device catalogue, read; every problem goes to `problems`.
[[nodiscard]] DeviceCatalogue loadDevices(const nlohmann::json& json, Problems& problems);

/// A board file read against its processor (`cpu`, loaded with the board's
/// model, and its system file) and the catalogue; `name` is how -m names
/// the processor. Every problem goes to `problems`.
[[nodiscard]] Board loadBoard(const nlohmann::json& json, const LoadedCpu& cpu, const std::string& name,
                              const System& system, const DeviceCatalogue& catalogue, Problems& problems);

/// Everything a board names, loaded and checked: its processor's machine
/// file (with the board's model) and system file, the catalogue, the board.
struct BoardFiles {
	std::string path; ///< the board file's
	std::string cpuPath; ///< its processor's machine file, beside it
	LoadedCpu cpu; ///< the processor
	System system; ///< its system file
	DeviceCatalogue catalogue; ///< devices.json, beside it
	Board board; ///< the board
};

/// A board file and the files it names, each beside it; every problem is
/// reported as an error at the file it is in. Nothing when there is any.
[[nodiscard]] std::optional<BoardFiles> loadBoardFiles(const std::string& path, Diagnostics& diagnostics);

} // namespace ptasm
