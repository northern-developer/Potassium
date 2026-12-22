#include "LinkerScript.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/SystemFile.h"
#include "ptasm/util/Text.h"

namespace ptbsp {

using ptasm::hex;

namespace {

constexpr uint64_t kStackSize = 0x1000; // picolibc's default
constexpr uint64_t kGlobalPointerReach = 0x800;

// The fixed addresses of the vectors, the reset vector's among them; none
// when the vectors are read from a register (RISC-V's mtvec).
std::set<uint64_t> fixedVectors(const ptasm::System& system) {
	std::set<uint64_t> addresses;
	for (const auto& [name, kind] : system.exceptions) {
		if (!kind.vectorFrom.empty()) {
			return {};
		}
		addresses.insert(kind.vector);
	}
	if (!addresses.empty() && system.hasResetPc) {
		addresses.insert(static_cast<uint64_t>(system.resetPc));
	}
	return addresses;
}

// One past the last vector: the highest plus the smallest distance between two.
uint64_t vectorsEnd(const std::set<uint64_t>& addresses) {
	uint64_t gap = UINT64_MAX;
	for (auto next = std::next(addresses.begin()); next != addresses.end(); ++next) {
		gap = std::min(gap, *next - *std::prev(next));
	}
	return *addresses.rbegin() + (gap == UINT64_MAX ? 0 : gap);
}

// The ABI's global pointer's symbol, when it has one (RISC-V's __global_pointer$).
std::optional<std::string> globalPointer(const ptasm::BoardFiles& files) {
	const nlohmann::json& abi = files.cpu.json.value("abi", nlohmann::json::object());
	if (abi.contains("globalPointer") && abi.at("globalPointer").contains("symbol")) {
		return abi.at("globalPointer").at("symbol").get<std::string>();
	}
	return std::nullopt;
}

std::string memory(const ptasm::Board& board) {
	std::string out = "MEMORY\n{\n";
	for (const auto& [name, region] : board.memory) {
		out += std::format("    {} ({}) : ORIGIN = {}, LENGTH = {}\n", name, region.kind == "ram" ? "rwx" : "rx",
		                   hex(region.base), hex(region.size));
	}
	return out + "}\n";
}

// Each fixed vector's input section at its address within `.vectors`,
// whose address is the lowest vector's: the reset entry's
// `.vectors.reset`, then each exception's `.vectors.<name>`, in address
// order. Code that outgrows its slot moves the location counter backwards,
// which the linker refuses.
std::string vectorEntries(const ptasm::System& system, const std::set<uint64_t>& fixed) {
	std::multimap<uint64_t, std::string> sections{{static_cast<uint64_t>(system.resetPc), "reset"}};
	for (const auto& [name, kind] : system.exceptions) {
		sections.emplace(kind.vector, name);
	}
	std::string out;
	for (const auto& [address, name] : sections) {
		if (address > *fixed.begin()) {
			out += std::format("        . = {};\n", hex(address - *fixed.begin()));
		}
		out += std::format("        KEEP(*(.vectors.{}))\n", name);
	}
	return out;
}

// Where vectors are read from a register, reset starts at the load region's
// base: `_start` is first, in `.text.start`, before `.text` can take it.
std::string startSection(const std::string& load) {
	return std::format("    .text.start :\n    {{\n        KEEP(*(.text.start))\n    }} > {} :text\n\n", load);
}

std::string vectors(const ptasm::System& system, const std::set<uint64_t>& fixed, const std::string& load) {
	if (fixed.empty()) {
		return startSection(load) +
		       std::format("    .vectors : ALIGN(4)\n    {{\n        KEEP(*(.vectors))\n    }} > {} :text\n\n", load);
	}
	return std::format("    .vectors {} :\n    {{\n{}        KEEP(*(.vectors))\n    }} > {} :text\n\n",
	                   hex(*fixed.begin()), vectorEntries(system, fixed), load);
}

std::string data(const std::optional<std::string>& pointer, const std::string& load) {
	std::string out = "    .data : ALIGN(8)\n    {\n        PROVIDE(__data_start = .);\n";
	if (pointer) {
		out += std::format("        PROVIDE({} = . + {});\n", *pointer, hex(kGlobalPointerReach));
		out += "        *(.sdata .sdata.* .srodata .srodata.*)\n";
	}
	out += "        *(.data .data.*)\n        . = ALIGN(8);\n        PROVIDE(__data_end = .);\n";
	return out + std::format("    }} > {} :data\n    PROVIDE(__data_source = LOADADDR(.data));\n\n", load);
}

std::string bss(const std::optional<std::string>& pointer, const std::string& load) {
	std::string out = "    .bss (NOLOAD) : ALIGN(8)\n    {\n        PROVIDE(__bss_start = .);\n";
	if (pointer) {
		out += "        *(.sbss .sbss.*)\n";
	}
	out += "        *(.bss .bss.* COMMON)\n        . = ALIGN(8);\n        PROVIDE(__bss_end = .);\n";
	return out + std::format("    }} > {} :data\n\n", load);
}

} // namespace

std::optional<std::string> layoutProblem(const ptasm::BoardFiles& files) {
	const ptasm::Board& board = files.board;
	if (!fixedVectors(files.system).empty() || !board.memory.contains(board.load)) {
		return std::nullopt;
	}
	std::optional<uint64_t> const reset =
	    files.system.hasResetPc ? std::optional<uint64_t>(static_cast<uint64_t>(files.system.resetPc)) : board.reset;
	uint64_t const base = board.memory.at(board.load).base;
	if (!reset || *reset == base) {
		return std::nullopt;
	}
	return std::format("the CPU resets at {:#x}, but _start is at the base of the load region '{}', {:#x}", *reset,
	                   board.load, base);
}

std::string linkerScript(const ptasm::BoardFiles& files) {
	const ptasm::Board& board = files.board;
	const std::string& load = board.load;
	std::set<uint64_t> const fixed = fixedVectors(files.system);
	std::optional<std::string> const pointer = globalPointer(files);
	std::string out = std::format("/* The linker script for {}, written by ptbsp; don't edit it. */\n\n",
	                              std::filesystem::path(files.path).filename().string());
	out += "ENTRY(_start)\n\n" + memory(board) + "\n";
	out += std::format("PROVIDE(__stack_size = {});\nPROVIDE(__stack = ORIGIN({}) + LENGTH({}));\n\n",
	                   hex(kStackSize), load, load);
	// Code and data in segments of their own, so neither is writable and
	// executable at once.
	out += "PHDRS\n{\n    text PT_LOAD FLAGS(5);\n    data PT_LOAD FLAGS(6);\n}\n\n";
	out += "SECTIONS\n{\n" + vectors(files.system, fixed, load);
	std::string const textAt = fixed.empty() ? "" : " " + hex(vectorsEnd(fixed));
	out += std::format("    .text{} :\n    {{\n        *(.text .text.*)\n    }} > {} :text\n\n", textAt, load);
	out += std::format("    .rodata :\n    {{\n        *(.rodata .rodata.*)\n    }} > {} :text\n\n", load);
	out += data(pointer, load) + bss(pointer, load);
	out += "    PROVIDE(__data_size = __data_end - __data_start);\n";
	out += "    PROVIDE(__bss_size = __bss_end - __bss_start);\n";
	out += "    PROVIDE(_end = __bss_end);\n    PROVIDE(__heap_start = __bss_end);\n";
	out += "    PROVIDE(__heap_end = __stack - __stack_size);\n}\n\n";
	out += "ASSERT(__heap_end >= __heap_start, \"the program and its stack don't fit the load region\")\n";
	return out;
}

} // namespace ptbsp
