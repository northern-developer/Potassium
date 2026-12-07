#include "StartCode.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/SystemFile.h"

namespace ptbsp {

namespace {

std::string hex(uint64_t value) { return std::format("0x{:X}", value); }

std::string constant(const std::string& name, uint64_t value) {
	return std::format(".EQU PTBSP_{}, {}\n", name, hex(value));
}

// The stop device's register a run ends with: the board loader has checked
// that one is writable with "pass" and "fail" values.
std::string stopConstants(const ptasm::BoardFiles& files) {
	const ptasm::BoardDevice& device = files.board.devices.at(files.board.stop);
	for (const auto& [name, entry] : files.catalogue.types.at(device.type).registers) {
		if (entry.access == "r" || !entry.values.contains("pass") || !entry.values.contains("fail")) {
			continue;
		}
		uint64_t const address = device.base + (static_cast<uint64_t>(entry.offset) * device.scale);
		// Without an exit code, a failing status writes the fail value alone.
		// With one, the code is an exit status's 8 bits, or fewer where the
		// register has less room above the shift.
		constexpr int kExitStatusBits = 8;
		int const shift = entry.exitShift.value_or(0);
		int const width = std::min(entry.bits - shift, kExitStatusBits);
		uint64_t const mask = entry.exitShift ? (uint64_t{1} << width) - 1 : 0;
		return constant("STOP", address) + constant("STOP_PASS", static_cast<uint64_t>(entry.values.at("pass"))) +
		       constant("STOP_FAIL", static_cast<uint64_t>(entry.values.at("fail"))) +
		       constant("STOP_SHIFT", static_cast<uint64_t>(shift)) + constant("STOP_MASK", mask);
	}
	return "";
}

// A board or catalogue name as part of a constant's: upper case, and an
// underscore for anything a ptasm name can't hold.
std::string constantName(const std::string& name) {
	std::string out;
	for (char const character : name) {
		auto const byte = static_cast<unsigned char>(character);
		bool const fits = std::isalnum(byte) != 0 || character == '_';
		out += fits ? static_cast<char>(std::toupper(byte)) : '_';
	}
	return out;
}

// Each device's base, then each of its registers' addresses (an array's first).
std::string deviceConstants(const ptasm::BoardFiles& files) {
	std::string out;
	for (const auto& [deviceName, device] : files.board.devices) {
		std::string const prefix = constantName(deviceName);
		out += constant(prefix + "_BASE", device.base);
		for (const auto& [name, entry] : files.catalogue.types.at(device.type).registers) {
			uint64_t const address = device.base + (static_cast<uint64_t>(entry.offset) * device.scale);
			out += constant(prefix + "_" + constantName(name), address);
		}
	}
	return out;
}

// A general register's number from a name the abi block uses: R<n>, or a
// name in the register list, its aliases followed to the register (no
// further than the list is long, should one name itself).
std::optional<int> registerNumber(const ::Machine& machine, const std::string& name) {
	std::string upper = constantName(name);
	for (std::size_t step = 0; step <= machine.registers.size(); ++step) {
		if (upper.size() > 1 && upper[0] == 'R' && upper.find_first_not_of("0123456789", 1) == std::string::npos) {
			return std::stoi(upper.substr(1));
		}
		auto const entry = std::ranges::find_if(
		    machine.registers, [&upper](const ::Register& candidate) { return constantName(candidate.name) == upper; });
		if (entry == machine.registers.end()) {
			return std::nullopt;
		}
		if (entry->alias.empty()) {
			return entry->number;
		}
		upper = constantName(entry->alias);
	}
	return std::nullopt;
}

std::optional<int> abiRegister(const ::Machine& machine, const nlohmann::json& value) {
	return value.is_string() ? registerNumber(machine, value.get<std::string>()) : std::nullopt;
}

// The registers a trap's frame holds, in ascending order: every general
// register the ABI doesn't have a function preserve, less those that hold
// a constant or are never a function's to change (the stack, global and
// thread pointers), plus the link register, which the call to the
// handler overwrites.
std::vector<int> frameRegisters(const ::Machine& machine) {
	const nlohmann::json& abi = machine.abi;
	std::set<int> kept;
	for (const nlohmann::json& name : abi.value("calleeSaved", nlohmann::json::array())) {
		if (auto number = abiRegister(machine, name)) {
			kept.insert(*number);
		}
	}
	for (const nlohmann::json& pointer : {abi.value("stack", nlohmann::json::object()).value("register", nlohmann::json()),
	                                      abi.value("globalPointer", nlohmann::json::object()).value("register", nlohmann::json()),
	                                      abi.value("threadPointer", nlohmann::json())}) {
		if (auto number = abiRegister(machine, pointer)) {
			kept.insert(*number);
		}
	}
	if (auto link = abiRegister(machine, abi.value("link", nlohmann::json()))) {
		kept.erase(*link);
	}
	for (const ::Register& entry : machine.registers) {
		if (entry.number && entry.constant && entry.space.empty()) {
			kept.insert(*entry.number);
		}
	}
	std::vector<int> saved;
	for (int number = 0; number < machine.description.regCount; ++number) {
		if (!kept.contains(number)) {
			saved.push_back(number);
		}
	}
	return saved;
}

// The frame's layout, as .EQU constants: the number, whether it is an
// interrupt's own number, the saved PC and status, then the registers;
// its size rounded up to the stack's alignment; and the red zone below
// the stack pointer a trap must step past first.
std::string frameConstants(const ::Machine& machine) {
	constexpr int kFixedWords = 4;
	int const word = machine.description.regBits / 8;
	std::string out = constant("FRAME_NUMBER", 0) + constant("FRAME_INTERRUPT", word) +
	                  constant("FRAME_PC", 2 * static_cast<uint64_t>(word)) +
	                  constant("FRAME_STATUS", 3 * static_cast<uint64_t>(word));
	uint64_t offset = kFixedWords * static_cast<uint64_t>(word);
	for (int const number : frameRegisters(machine)) {
		out += constant(std::format("FRAME_R{}", number), offset);
		offset += static_cast<uint64_t>(word);
	}
	const nlohmann::json stack = machine.abi.value("stack", nlohmann::json::object());
	auto const align = std::max<uint64_t>(1, stack.value("align", uint64_t{1}));
	offset = (offset + align - 1) / align * align;
	return out + constant("FRAME_SIZE", offset) + constant("RED_ZONE", stack.value("redZone", uint64_t{0}));
}

// Each handler's name by its number: the exceptions with numbers of their
// own (one with a number in each mode, in each), and the interrupts that
// give their own number (RISC-V's), apart.
struct Handlers {
	std::map<int, std::string> exceptions;
	std::map<int, std::string> interrupts;
};

Handlers handlers(const ptasm::System& system) {
	Handlers out;
	for (const auto& [name, kind] : system.exceptions) {
		if (kind.fromInterrupt) {
			continue;
		}
		if (kind.numberByMode.empty()) {
			out.exceptions[kind.number] = name + "_handler";
		}
		for (const auto& [mode, number] : kind.numberByMode) {
			out.exceptions[number] = name + "_handler";
		}
	}
	for (const auto& [name, input] : system.interrupts) {
		if (input.number) {
			out.interrupts[*input.number] = name + "_handler";
		}
	}
	return out;
}

// A table of handler addresses by number, 0 where no exception has the
// number, so the entry calls default_handler.
std::string table(const std::string& label, const std::map<int, std::string>& byNumber) {
	if (byNumber.empty()) {
		return "";
	}
	std::string out = label + ":\n";
	for (int number = 0; number <= byNumber.rbegin()->first; ++number) {
		auto const found = byNumber.find(number);
		out += std::format("    .ADDR {}\n", found == byNumber.end() ? std::string("0") : found->second);
	}
	return out;
}

std::string tableSize(const std::string& name, const std::map<int, std::string>& byNumber) {
	return constant(name, byNumber.empty() ? 0 : static_cast<uint64_t>(byNumber.rbegin()->first) + 1);
}

// The lines between the template's markers, copied once per fixed vector.
constexpr std::string_view kEachVector = "; ptbsp: each vector\n";
constexpr std::string_view kEnd = "; ptbsp: end\n";

// Each exception with a fixed vector gets the template's slot, in its own
// input section (`.vectors.<name>`, which link.ld places at the vector),
// with PTBSP_EXCEPTION set to its number.
std::string vectorSlots(const ptasm::System& system, const std::string& slot) {
	std::string out;
	for (const auto& [name, kind] : system.exceptions) {
		if (!kind.vectorFrom.empty()) {
			continue;
		}
		out += std::format("\n.SECTION .vectors.{}\nPTBSP_EXCEPTION .SET {}\n{}", name, kind.number, slot);
	}
	return out;
}

} // namespace

std::filesystem::path startTemplatePath(const ptasm::BoardFiles& files) {
	std::filesystem::path const cpu(files.cpuPath);
	return cpu.parent_path() / (cpu.stem().string() + ".start.asm");
}

std::filesystem::path trapTemplatePath(const ptasm::BoardFiles& files) {
	std::filesystem::path const cpu(files.cpuPath);
	return cpu.parent_path() / (cpu.stem().string() + ".trap.asm");
}

std::string startCode(const ptasm::BoardFiles& files, const std::string& templateText) {
	std::string const board = std::filesystem::path(files.path).filename().string();
	std::string const from = startTemplatePath(files).filename().string();
	return std::format("; The start-up code for {}, written by ptbsp from {}; don't edit it.\n", board, from) +
	       ".include \"board.inc\"\n\n" + templateText;
}

std::string boardInclude(const ptasm::BoardFiles& files, bool withTrap) {
	std::string const board = std::filesystem::path(files.path).filename().string();
	std::string out = std::format("; The constants of {}, written by ptbsp; don't edit it.\n", board) +
	                  stopConstants(files) + deviceConstants(files);
	if (withTrap) {
		Handlers const byNumber = handlers(files.system);
		out += frameConstants(files.cpu.machine) + tableSize("EXCEPTION_COUNT", byNumber.exceptions) +
		       tableSize("INTERRUPT_COUNT", byNumber.interrupts);
	}
	return out;
}

std::string trapCode(const ptasm::BoardFiles& files, const std::string& templateText) {
	Handlers const byNumber = handlers(files.system);
	std::string out = std::format("\n; The trap entry, from {} and the system file's exceptions.\n\n",
	                              trapTemplatePath(files).filename().string());
	std::set<std::string> names;
	for (const auto& [number, name] : byNumber.exceptions) {
		names.insert(name);
	}
	for (const auto& [number, name] : byNumber.interrupts) {
		names.insert(name);
	}
	for (const std::string& name : names) {
		out += ".weak " + name + "\n";
	}
	out += "\n.SECTION .rodata\n.ALIGN 4\n" + table("ptbsp_exceptions", byNumber.exceptions) +
	       table("ptbsp_interrupts", byNumber.interrupts);

	std::string rest = templateText;
	std::string slot;
	auto const begin = rest.find(kEachVector);
	auto const end = begin == std::string::npos ? std::string::npos : rest.find(kEnd, begin);
	if (end != std::string::npos) {
		slot = rest.substr(begin + kEachVector.size(), end - begin - kEachVector.size());
		rest.erase(begin, end + kEnd.size() - begin);
	}
	return out + vectorSlots(files.system, slot) + "\n" + rest;
}

} // namespace ptbsp
