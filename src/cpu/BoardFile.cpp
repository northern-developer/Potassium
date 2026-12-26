#include "ptasm/cpu/BoardFile.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/MachineFiles.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/FileKind.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/SystemFile.h"
#include "Reading.h"

namespace ptasm {

namespace {

using Json = nlohmann::json;

constexpr int kMaxAddressBits = 64;
constexpr int kBitsPerByte = 8;
const std::set<uint64_t> kRegisterBits = {8, 16, 32, 64}; // NOLINT(cert-err58-cpp) -- a constant set, built once

// One past the last address of `bits` address bits.
uint64_t addressLimit(int bits) {
	return bits >= kMaxAddressBits ? UINT64_MAX : (uint64_t{1} << bits);
}

// --- the catalogue

class CatalogueReader {
public:
	explicit CatalogueReader(Problems& problems) : problems(&problems) {}

	DeviceCatalogue run(const Json& json) {
		if (!json.is_object()) {
			problem("the top level must be an object");
			return catalogue;
		}
		if (std::optional<std::string> const problem = versionProblem(json, FileKind::devices)) {
			problems->push_back(*problem);
			return catalogue;
		}
		unknownKeys(json, {"$schema", "kind", "schemaVersion", "devices"}, "device catalogue", *problems);
		const Json& devices = json.value("devices", Json());
		if (!devices.is_object()) {
			problem(R"("devices" must be an object: each type of device by its name)");
			return catalogue;
		}
		for (const auto& [name, value] : devices.items()) {
			ProblemsAt const scope(*problems, pointer({"devices", name}));
			std::string const context = std::format("device type '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
			} else {
				catalogue.types[name] = oneType(value, context);
			}
		}
		return catalogue;
	}

private:
	Problems* problems;
	DeviceCatalogue catalogue;

	void problem(std::string message) { problems->push_back(std::move(message)); }

	DeviceType oneType(const Json& value, const std::string& context) {
		unknownKeys(value, {"compatible", "size", "scale", "registers", "outputs", "lines", "properties", "renode"}, context,
		            *problems);
		DeviceType type{.compatible = value.value("compatible", "")};
		if (!value.contains("compatible") || !value.at("compatible").is_string() || type.compatible.empty()) {
			problem(context + R"(: "compatible" must be its devicetree name, as "ns16550a")");
		}
		std::optional<uint64_t> const size = amountAt(value, "size");
		if (!size || *size == 0) {
			problem(context + R"(: "size" must be the bytes it takes, as "0x1000" or "64K")");
		} else {
			type.size = *size;
		}
		type.scale = static_cast<int>(positive(value, "scale", context).value_or(1));
		type.lines = static_cast<int>(positive(value, "lines", context).value_or(0));
		if (value.contains("outputs")) {
			type.outputs = outputs(value.at("outputs"), context);
		}
		if (value.contains("properties")) {
			type.props = props(value.at("properties"), context);
		}
		if (value.contains("registers")) {
			registers(value.at("registers"), type, context);
		}
		if (value.contains("renode")) {
			type.renode = renode(value.at("renode"), context + ": \"renode\"");
		}
		return type;
	}

	// A JSON string, whole number or boolean as the text a platform file gets.
	static std::optional<std::string> asText(const Json& value) {
		if (value.is_string()) {
			return value.get<std::string>();
		}
		if (value.is_number_unsigned()) {
			return std::to_string(value.get<uint64_t>());
		}
		if (value.is_boolean()) {
			return value.get<bool>() ? "true" : "false";
		}
		return std::nullopt;
	}

	RenodeDevice renode(const Json& value, const std::string& context) {
		RenodeDevice result;
		if (!value.is_object()) {
			problem(context + ": must be an object");
			return result;
		}
		unknownKeys(value, {"type", "outputs", "props"}, context, *problems);
		if (!value.contains("type") || !value.at("type").is_string() || value.at("type").get<std::string>().empty()) {
			problem(context + R"(: "type" must be Renode's peripheral class, as "UART.NS16550")");
		} else {
			result.type = value.at("type").get<std::string>();
		}
		for (const char* key : {"outputs", "props"}) {
			if (!value.contains(key)) {
				continue;
			}
			if (!value.at(key).is_object()) {
				problem(std::format(R"({}: "{}" must be an object)", context, key));
				continue;
			}
			std::map<std::string, std::string>& into = std::string(key) == "outputs" ? result.outputs : result.props;
			for (const auto& [name, text] : value.at(key).items()) {
				if (std::optional<std::string> const written = asText(text); written && !written->empty()) {
					into[name] = *written;
				} else {
					problem(std::format(R"({}: "{}" "{}" must be a string, a whole number or a boolean)", context, key,
					                    name));
				}
			}
		}
		return result;
	}

	// `key`, a whole number from 1, if it is there.
	std::optional<uint64_t> positive(const Json& value, const std::string& key, const std::string& context) {
		if (!value.contains(key)) {
			return std::nullopt;
		}
		constexpr uint64_t kMost = 1U << 30U;
		std::optional<uint64_t> const number = amountAt(value, key);
		if (!number || *number == 0 || *number > kMost) {
			problem(std::format(R"({}: "{}" must be a whole number from 1)", context, key));
			return std::nullopt;
		}
		return number;
	}

	std::vector<std::string> outputs(const Json& list, const std::string& context) {
		std::set<std::string> seen;
		bool const valid = list.is_array() && std::ranges::all_of(list, [&](const Json& name) {
			return name.is_string() && !name.get<std::string>().empty() && seen.insert(name.get<std::string>()).second;
		});
		if (!valid) {
			problem(context + R"(: "outputs" must list its interrupt outputs, each named once)");
			return {};
		}
		return list.get<std::vector<std::string>>();
	}

	std::map<std::string, int64_t> props(const Json& json, const std::string& context) {
		std::map<std::string, int64_t> result;
		if (!json.is_object()) {
			problem(context + R"(: "properties" must be an object: each property by its default)");
			return result;
		}
		for (const auto& [name, value] : json.items()) {
			std::optional<uint64_t> const number = amountOf(value);
			if (!number || *number > INT64_MAX) {
				problem(std::format(R"({}: property '{}' must be a whole number from 0)", context, name));
			} else {
				result[name] = static_cast<int64_t>(*number);
			}
		}
		return result;
	}

	void registers(const Json& json, DeviceType& type, const std::string& context) {
		if (!json.is_object()) {
			problem(context + R"(: "registers" must be an object: each register by its name)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::string const where = std::format("{}: register '{}'", context, name);
			if (!value.is_object()) {
				problem(where + ": must be an object");
			} else if (std::optional<DeviceRegister> entry = oneRegister(value, where)) {
				inside(*entry, type, where);
				type.registers[name] = std::move(*entry);
			}
		}
	}

	std::optional<DeviceRegister> oneRegister(const Json& value, const std::string& where) {
		unknownKeys(value, {"offset", "bits", "access", "count", "stride", "values", "exitCode"}, where, *problems);
		DeviceRegister entry{.access = value.value("access", "")};
		std::optional<uint64_t> const offset = amountAt(value, "offset");
		std::optional<uint64_t> const bits = amountAt(value, "bits");
		if (!offset || *offset > INT64_MAX) {
			problem(where + R"(: "offset" must be a whole number from 0)");
			return std::nullopt;
		}
		if (!bits || !kRegisterBits.contains(*bits)) {
			problem(where + R"(: "bits" must be 8, 16, 32 or 64)");
			return std::nullopt;
		}
		entry.offset = static_cast<int64_t>(*offset);
		entry.bits = static_cast<int>(*bits);
		if (entry.access != "r" && entry.access != "w" && entry.access != "rw") {
			problem(where + R"(: "access" must be "r", "w" or "rw")");
		}
		entry.count = static_cast<int>(positive(value, "count", where).value_or(1));
		std::optional<uint64_t> const stride = amountAt(value, "stride");
		if (entry.count > 1 && (!stride || std::cmp_less(*stride, entry.bits / kBitsPerByte))) {
			problem(where + R"(: an array needs a "stride" of at least its bytes)");
		}
		entry.stride = static_cast<int64_t>(stride.value_or(0));
		if (value.contains("values")) {
			entry.values = values(value.at("values"), entry.bits, where);
		}
		if (value.contains("exitCode")) {
			entry.exitShift = exitShift(value.at("exitCode"), entry.bits, where);
		}
		return entry;
	}

	std::optional<int> exitShift(const Json& json, int bits, const std::string& where) {
		if (json.is_object()) {
			unknownKeys(json, {"shift"}, where + ": \"exitCode\"", *problems);
			std::optional<uint64_t> const shift = amountAt(json, "shift");
			if (shift && std::cmp_less(*shift, bits)) {
				return static_cast<int>(*shift);
			}
		}
		problem(std::format(R"({}: "exitCode" must be an object with a "shift" from 0 to {})", where, bits - 1));
		return std::nullopt;
	}

	std::map<std::string, int64_t> values(const Json& json, int bits, const std::string& where) {
		std::map<std::string, int64_t> result;
		if (!json.is_object()) {
			problem(where + R"(: "values" must be an object: each value by its name)");
			return result;
		}
		for (const auto& [name, value] : json.items()) {
			std::optional<uint64_t> const number = amountOf(value);
			if (!number || (bits < kMaxAddressBits && *number >= (uint64_t{1} << bits)) || *number > INT64_MAX) {
				problem(std::format("{}: value '{}' must fit its {} bits", where, name, bits));
			} else {
				result[name] = static_cast<int64_t>(*number);
			}
		}
		return result;
	}

	// A register's last byte is inside the type's size.
	void inside(const DeviceRegister& entry, const DeviceType& type, const std::string& where) {
		auto const first = static_cast<uint64_t>(entry.offset + ((entry.count - 1) * entry.stride));
		auto const last = (first * static_cast<uint64_t>(type.scale)) + static_cast<uint64_t>(entry.bits / kBitsPerByte);
		if (type.size > 0 && last > type.size) {
			problem(std::format("{}: it ends past the type's size, 0x{:X}", where, type.size));
		}
	}
};

// --- the board

class BoardReader {
public:
	BoardReader(const LoadedCpu& cpu, const System& system, const DeviceCatalogue& catalogue, Problems& problems)
	    : cpu(&cpu), system(&system), catalogue(&catalogue), problems(&problems) {}

	Board run(const Json& json, const std::string& name) {
		if (!json.is_object()) {
			problem("the top level must be an object");
			return board;
		}
		if (std::optional<std::string> const problem = versionProblem(json, FileKind::board)) {
			problems->push_back(*problem);
			return board;
		}
		unknownKeys(json,
		            {"$schema", "kind", "schemaVersion", "machine", "model", "cpus", "clockHz", "memory", "devices", "console",
		             "stop", "load", "reset"},
		            "board file", *problems);
		header(json, name);
		part(json, "memory", &BoardReader::memory);
		part(json, "devices", &BoardReader::devices);
		wiring();
		overlaps();
		roles(json);
		reset(json);
		return board;
	}

private:
	const LoadedCpu* cpu;
	const System* system;
	const DeviceCatalogue* catalogue;
	Problems* problems;
	Board board;

	void problem(std::string message) { problems->push_back(std::move(message)); }

	void part(const Json& json, const std::string& key, void (BoardReader::*read)(const Json&)) {
		ProblemsAt const scope(*problems, "/" + key);
		if (!json.contains(key) || !json.at(key).is_object()) {
			problem(std::format(R"("{}" must be an object: each by its name)", key));
			return;
		}
		(this->*read)(json.at(key));
	}

	void header(const Json& json, const std::string& name) {
		if (!json.contains("machine") || !json.at("machine").is_string()) {
			problem(std::format(R"("machine" must name its machine file, as "machine": "{}")", name));
		} else if (json.at("machine").get<std::string>() != name) {
			problem(std::format(R"("machine" is "{}", but it was read against {})",
			                    json.at("machine").get<std::string>(), name));
		}
		board.processor = name;
		board.model = json.value("model", "");
		if (json.contains("model") &&
		    (!json.at("model").is_string() || std::ranges::find(cpu->models, board.model) == cpu->models.end())) {
			problem(std::format(R"("model": '{}' isn't a model of {})", json.at("model").dump(), name));
		}
		if (json.contains("cpus") && json.at("cpus") != 1) {
			problem(R"("cpus": this ptasm describes boards of one CPU)");
		}
		if (json.contains("clockHz")) {
			std::optional<uint64_t> const clock = amountOf(json.at("clockHz"));
			if (!clock || *clock == 0) {
				problem(R"("clockHz" must be the board's clock, a whole number from 1)");
			}
			board.clockHz = clock;
		}
	}

	// `key`, an address on the processor's bus.
	std::optional<uint64_t> address(const Json& value, const std::string& key, const std::string& context) {
		std::optional<uint64_t> const number = amountAt(value, key);
		if (!number || *number >= addressLimit(cpu->machine.description.addressBits)) {
			problem(std::format(R"({}: "{}" must be an address of {}'s {} bits)", context, key, board.processor,
			                    cpu->machine.description.addressBits));
			return std::nullopt;
		}
		return number;
	}

	// --- memory

	void memory(const Json& json) {
		for (const auto& [name, value] : json.items()) {
			ProblemsAt const scope(*problems, pointer({"memory", name}));
			std::string const context = std::format("region '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
				continue;
			}
			unknownKeys(value, {"base", "size", "kind"}, context, *problems);
			BoardRegion region{.kind = value.value("kind", "")};
			region.base = address(value, "base", context).value_or(0);
			std::optional<uint64_t> const size = amountAt(value, "size");
			if (!size || *size == 0) {
				problem(context + R"(: "size" must be its bytes, as "128M")");
			}
			region.size = size.value_or(0);
			if (region.kind != "ram" && region.kind != "rom" && region.kind != "flash") {
				problem(context + R"(: "kind" must be "ram", "rom" or "flash")");
			}
			board.memory[name] = region;
		}
	}

	// --- devices

	void devices(const Json& json) {
		for (const auto& [name, value] : json.items()) {
			ProblemsAt const scope(*problems, pointer({"devices", name}));
			std::string const context = std::format("device '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
				continue;
			}
			unknownKeys(value, {"type", "base", "size", "scale", "interrupts", "properties", "byteOrder"}, context, *problems);
			std::string const typeName = value.value("type", "");
			auto const type = catalogue->types.find(typeName);
			if (type == catalogue->types.end()) {
				problem(std::format(R"({}: "type": '{}' isn't in the device catalogue)", context, typeName));
				continue;
			}
			board.devices[name] = oneDevice(value, typeName, type->second, context);
		}
	}

	BoardDevice oneDevice(const Json& value, const std::string& typeName, const DeviceType& type,
	                      const std::string& context) {
		BoardDevice device{.type = typeName, .size = type.size, .scale = type.scale, .props = type.props};
		device.base = address(value, "base", context).value_or(0);
		if (value.contains("size")) {
			std::optional<uint64_t> const size = amountAt(value, "size");
			if (!size || *size == 0) {
				problem(context + R"(: "size" must be the bytes it takes)");
			}
			device.size = size.value_or(type.size);
		}
		if (value.contains("scale")) {
			std::optional<uint64_t> const scale = amountAt(value, "scale");
			if (!scale || *scale == 0) {
				problem(context + R"(: "scale" must be a whole number from 1)");
			}
			device.scale = static_cast<int>(scale.value_or(1));
		}
		if (value.contains("properties")) {
			overrideProps(value.at("properties"), device, context);
		}
		device.byteOrder = value.value("byteOrder", cpu->machine.description.byteOrder == ByteOrder::big ? "big" : "little");
		if (device.byteOrder != "big" && device.byteOrder != "little") {
			problem(context + R"(: "byteOrder" must be "little" or "big")");
		}
		if (value.contains("interrupts")) {
			device.irq = irq(value.at("interrupts"), type, context);
		}
		return device;
	}

	void overrideProps(const Json& json, BoardDevice& device, const std::string& context) {
		if (!json.is_object()) {
			problem(context + R"(: "properties" must be an object: each property of its type by its value)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::optional<uint64_t> const number = amountOf(value);
			if (!device.props.contains(name)) {
				problem(std::format("{}: type '{}' has no property '{}'", context, device.type, name));
			} else if (!number || *number > INT64_MAX) {
				problem(std::format("{}: property '{}' must be a whole number from 0", context, name));
			} else {
				device.props[name] = static_cast<int64_t>(*number);
			}
		}
	}

	// Each output by name, or one {to, line} for a type with one output.
	std::map<std::string, BoardIrq> irq(const Json& json, const DeviceType& type, const std::string& context) {
		std::map<std::string, BoardIrq> result;
		if (json.is_object() && json.contains("to")) {
			if (type.outputs.size() != 1) {
				problem(context + R"(: "interrupts": its type has more than one output, so each is named)");
			} else if (std::optional<BoardIrq> one = oneIrq(json, context)) {
				result[type.outputs.front()] = *one;
			}
			return result;
		}
		if (!json.is_object()) {
			problem(context + R"(: "interrupts" must be {"to": ..., "line": ...}, or one of those for each output)");
			return result;
		}
		for (const auto& [output, value] : json.items()) {
			if (std::ranges::find(type.outputs, output) == type.outputs.end()) {
				problem(std::format("{}: \"interrupts\": its type has no output '{}'", context, output));
			} else if (std::optional<BoardIrq> one = oneIrq(value, context)) {
				result[output] = *one;
			}
		}
		return result;
	}

	std::optional<BoardIrq> oneIrq(const Json& value, const std::string& context) {
		if (!value.is_object() || !value.contains("to") || !value.at("to").is_string()) {
			problem(context + R"(: "interrupts": each output is {"to": device or "cpu.<input>", "line": n})");
			return std::nullopt;
		}
		unknownKeys(value, {"to", "line"}, context + R"(: "interrupts")", *problems);
		BoardIrq result{.to = value.at("to").get<std::string>()};
		if (value.contains("line")) {
			std::optional<uint64_t> const line = amountAt(value, "line");
			if (!line || *line > INT32_MAX) {
				problem(context + R"(: "interrupts": "line" must be a whole number from 0)");
			} else {
				result.line = static_cast<int>(*line);
			}
		}
		return result;
	}

	// Each interrupt reaches a receiver that has it: a device's lines, or
	// an input of the system file's "interrupts".
	void wiring() {
		for (const auto& [name, device] : board.devices) {
			ProblemsAt const scope(*problems, pointer({"devices", name, "interrupts"}));
			for (const auto& [output, irq] : device.irq) {
				std::string const context = std::format("device '{}': output '{}'", name, output);
				if (irq.to.starts_with("cpu.")) {
					toCpu(irq, context);
				} else {
					toDevice(irq, context);
				}
			}
		}
	}

	void toCpu(const BoardIrq& irq, const std::string& context) {
		std::string const input = irq.to.substr(4);
		auto const found = system->interrupts.find(input);
		if (found == system->interrupts.end()) {
			problem(std::format(R"({}: '{}' isn't an input of the system file's "interrupts")", context, input));
			return;
		}
		lineOf(irq, found->second.lines, std::format("the CPU's '{}'", input), context);
	}

	void toDevice(const BoardIrq& irq, const std::string& context) {
		auto const found = board.devices.find(irq.to);
		if (found == board.devices.end()) {
			problem(std::format(R"({}: '{}' isn't a device of the board, nor "cpu.<input>")", context, irq.to));
			return;
		}
		int const lines = catalogue->types.at(found->second.type).lines;
		if (lines == 0) {
			problem(std::format("{}: device '{}' receives no interrupt lines", context, irq.to));
			return;
		}
		lineOf(irq, lines, std::format("device '{}'", irq.to), context);
	}

	// A receiver with lines needs a line below their count; one without,
	// none.
	void lineOf(const BoardIrq& irq, int lines, const std::string& receiver, const std::string& context) {
		if (lines == 0 && irq.line) {
			problem(std::format(R"({}: {} has no lines, so no "line")", context, receiver));
		} else if (lines > 0 && (!irq.line || *irq.line >= lines)) {
			problem(std::format(R"({}: {} has {} lines: "line" must be one, from 0 to {})", context, receiver, lines,
			                    lines - 1));
		}
	}

	// No two regions or devices share an address.
	void overlaps() {
		struct Span {
			std::string what;
			uint64_t base;
			uint64_t size;
		};
		std::vector<Span> spans;
		spans.reserve(board.memory.size() + board.devices.size());
		for (const auto& [name, region] : board.memory) {
			spans.push_back({.what = std::format("region '{}'", name), .base = region.base, .size = region.size});
		}
		for (const auto& [name, device] : board.devices) {
			spans.push_back({.what = std::format("device '{}'", name), .base = device.base, .size = device.size});
		}
		std::ranges::sort(spans, {}, &Span::base);
		uint64_t const limit = addressLimit(cpu->machine.description.addressBits);
		for (size_t index = 0; index < spans.size(); ++index) {
			const Span& span = spans[index];
			if (span.size > limit - span.base) {
				problem(std::format("{} runs past the end of the address space", span.what));
			} else if (index + 1 < spans.size() && span.base + span.size > spans[index + 1].base) {
				problem(std::format("{} overlaps {}", span.what, spans[index + 1].what));
			}
		}
	}

	// --- console, stop, load

	void roles(const Json& json) {
		board.console = role(json, "console", "a device, the one text goes out on");
		board.stop = role(json, "stop", "a device a write to which ends a run");
		if (auto const found = board.devices.find(board.stop); found != board.devices.end()) {
			const DeviceType& type = catalogue->types.at(found->second.type);
			if (std::ranges::none_of(type.registers, [](const auto& item) {
				    const DeviceRegister& entry = item.second;
				    return entry.access != "r" && entry.values.contains("pass") && entry.values.contains("fail");
			    })) {
				problem(std::format(R"("stop": type '{}' has no writable register with "pass" and "fail" values)",
				                    found->second.type));
			}
		}
		board.load = json.value("load", "");
		if (!json.contains("load")) {
			return;
		}
		ProblemsAt const scope(*problems, "/load");
		auto const region = board.memory.find(board.load);
		if (!json.at("load").is_string() || region == board.memory.end() || region->second.kind != "ram") {
			problem(R"("load" must name a "ram" region of "memory": the one a program is loaded into)");
		}
	}

	// "reset": the CPU's reset address, a region's base or an address in
	// one, where the system file leaves it to the implementation (RISC-V).
	void reset(const Json& json) {
		if (!json.contains("reset")) {
			return;
		}
		ProblemsAt const scope(*problems, "/reset");
		const Json& value = json.at("reset");
		std::optional<uint64_t> address;
		if (value.is_string() && board.memory.contains(value.get<std::string>())) {
			address = board.memory.at(value.get<std::string>()).base;
		} else if (std::optional<uint64_t> const number = amountOf(value);
		           number && std::ranges::any_of(board.memory, [&](const auto& item) {
			           return *number >= item.second.base && *number - item.second.base < item.second.size;
		           })) {
			address = number;
		}
		if (!address) {
			problem(R"("reset" must name a region of "memory", or be an address in one)");
		} else if (system->hasResetPc) {
			problem(std::format(R"("reset": the system file gives the reset vector, {:#x}, the only source of it)",
			                    system->resetPc));
		} else {
			board.reset = address;
		}
	}

	std::string role(const Json& json, const std::string& key, const std::string& what) {
		if (!json.contains(key)) {
			return "";
		}
		ProblemsAt const scope(*problems, "/" + key);
		std::string const name = json.at(key).is_string() ? json.at(key).get<std::string>() : "";
		if (!board.devices.contains(name)) {
			problem(std::format(R"("{}" must name {})", key, what));
		}
		return name;
	}
};

} // namespace

std::string cataloguePathFor(const std::string& boardPath) {
	return (std::filesystem::path(boardPath).parent_path() / "devices.json").string();
}

DeviceCatalogue loadDevices(const nlohmann::json& json, Problems& problems) {
	return CatalogueReader(problems).run(json);
}

Board loadBoard(const nlohmann::json& json, const LoadedCpu& cpu, const std::string& name, const System& system,
                const DeviceCatalogue& catalogue, Problems& problems) {
	return BoardReader(cpu, system, catalogue, problems).run(json, name);
}

namespace {

void reportAt(const Problems& problems, const std::string& path, Diagnostics& diagnostics) {
	for (const Problem& problem : problems) {
		diagnostics.configError(problem.message, path);
	}
}

// The board's "machine" and "model", which say which machine file to load.
std::optional<std::pair<std::string, std::optional<std::string>>> machineOf(const Json& board) {
	if (!board.is_object() || !board.contains("machine") || !board.at("machine").is_string()) {
		return std::nullopt;
	}
	std::optional<std::string> model;
	if (board.contains("model") && board.at("model").is_string()) {
		model = board.at("model").get<std::string>();
	}
	return std::pair(board.at("machine").get<std::string>(), model);
}

} // namespace

std::optional<BoardFiles> loadBoardFiles(const std::string& path, Diagnostics& diagnostics) {
	std::optional<Json> const board = readJsonFile(path, "board file", diagnostics);
	if (!board) {
		return std::nullopt;
	}
	if (std::optional<std::string> const problem = versionProblem(*board, FileKind::board)) {
		diagnostics.configError(*problem, path);
		return std::nullopt;
	}
	auto const processor = machineOf(*board);
	if (!processor) {
		diagnostics.configError(R"("machine" must name its machine file, as "machine": "RV32I")", path);
		return std::nullopt;
	}
	std::string const cpuPath = (std::filesystem::path(path).parent_path() / (processor->first + ".json")).string();
	std::optional<LoadedCpu> cpu = loadCpuFile(cpuPath, diagnostics, processor->second);
	if (diagnostics.errorCount() > 0 || !cpu) {
		return std::nullopt;
	}
	std::optional<System> system = loadSystemFile(cpuPath, *cpu, diagnostics);
	std::string const cataloguePath = cataloguePathFor(path);
	std::optional<Json> const devices = readJsonFile(cataloguePath, "device catalogue", diagnostics);
	if (!system || !devices) {
		return std::nullopt;
	}
	Problems catalogueProblems;
	DeviceCatalogue catalogue = loadDevices(*devices, catalogueProblems);
	reportAt(catalogueProblems, cataloguePath, diagnostics);
	Problems problems;
	Board loaded = loadBoard(*board, *cpu, processor->first, *system, catalogue, problems);
	reportAt(problems, path, diagnostics);
	if (diagnostics.errorCount() > 0) {
		return std::nullopt;
	}
	return BoardFiles{.path = path,
	                  .cpuPath = cpuPath,
	                  .cpu = std::move(*cpu),
	                  .system = std::move(*system),
	                  .catalogue = std::move(catalogue),
	                  .board = std::move(loaded)};
}

} // namespace ptasm
