#include "ptasm/cpu/SystemFile.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <limits>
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
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/FileKind.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/Semantics.h"
#include "Reading.h"
#include "ptasm/util/Text.h"

namespace ptasm {

namespace {

using Json = nlohmann::json;

constexpr int kMaxBits = 64;
constexpr int kSignedBits = 63; // every non-negative int64_t fits this many bits

const std::set<std::string>& raisers() {
	static const std::set<std::string> kRaisers = {"trap", "decode", "privilege", "access", "memory", "interrupt"};
	return kRaisers;
}

// What a write to a register may do, each defined once for every writer.
const std::set<std::string>& effectCatalogue() {
	static const std::set<std::string> kEffects = {"modeChange", "interruptRecheck", "jump",     "zeroClears",
	                                               "levelStatus", "timerControl",    "powerDown", "tlbChange",
	                                               "cacheBlock",  "warl",            "previousPc"};
	return kEffects;
}

bool fits(int64_t value, int bits) {
	return value >= 0 && (bits > kSignedBits || value < (int64_t{1} << bits));
}

// One of `names`, by name, any case; null for none.
template <typename Value>
const Value* findAnyCase(const std::map<std::string, Value>& names, const std::string& name) {
	auto const found = std::ranges::find_if(names, [&](const auto& item) { return upper(item.first) == upper(name); });
	return found == names.end() ? nullptr : &found->second;
}

// The applied model's own reset values and misaligned access, over the
// file's (SPEC-SYS-7); a base model's entry isn't inherited.
void applyModel(System& system, const std::string& model) {
	auto const own = system.models.find(model);
	if (own == system.models.end()) {
		return;
	}
	for (const auto& [name, value] : own->second.reset) {
		if (upper(name) == "PC") {
			system.resetPc = value;
			system.hasResetPc = true;
			continue;
		}
		for (auto& [written, entry] : system.registers) {
			if (upper(written) == upper(name)) {
				entry.reset = value;
			}
		}
	}
	if (own->second.misaligned) {
		system.misaligned = *own->second.misaligned;
	}
}

// {"trap": name}: the exception's name; nothing for any other value.
std::optional<std::string> trapOf(const Json& value) {
	if (value.is_object() && value.size() == 1 && value.contains("trap") && value.at("trap").is_string()) {
		return value.at("trap").get<std::string>();
	}
	return std::nullopt;
}

// NOLINTBEGIN(misc-no-recursion): nodes nest.
// Every "REG.FIELD" a semantics names.
void collectFields(const SemNode& node, std::set<std::string>& names) {
	if (node.kind == SemNode::Kind::name && node.name.find('.') != std::string::npos && node.name != "pc.next") {
		names.insert(node.name);
	}
	for (const SemNode& argument : node.args) {
		collectFields(argument, names);
	}
}
// NOLINTEND(misc-no-recursion)

// Every trap(name) the machine file's semantics raise.
std::set<std::string> trapsOf(const LoadedCpu& cpu) {
	std::set<std::string> names;
	const InstructionSet& isa = cpu.cpu.isa();
	for (const std::string& mnemonic : isa.mnemonics()) {
		for (const std::string& form : isa.formsOf(mnemonic)) {
			const Encoding* encoding = isa.find(mnemonic, form);
			if (encoding == nullptr || !encoding->semantics) {
				continue;
			}
			std::string error;
			if (std::optional<std::vector<SemNode>> const statements = parseSemantics(*encoding->semantics, error)) {
				std::vector<std::string> traps;
				for (const SemNode& statement : *statements) {
					collectTraps(statement, traps);
				}
				names.insert(traps.begin(), traps.end());
			}
		}
	}
	return names;
}

class Reader {
public:
	Reader(const LoadedCpu& cpu, Problems& problems) : cpu(&cpu), problems(&problems) {}

	System run(const Json& json, const std::string& name) {
		if (!json.is_object()) {
			problems->push_back("the top level must be an object");
			return system;
		}
		if (std::optional<std::string> const problem = versionProblem(json, FileKind::system)) {
			problems->push_back(*problem);
			return system;
		}
		unknownKeys(json,
		            {"$schema", "kind", "schemaVersion", "machine", "privilege", "spaces", "registers", "exceptions", "interrupts", "entry",
		             "memory", "models"},
		            "system file", *problems);
		header(json, name);
		// The exceptions first: the rest name them.
		part(json, "exceptions", &Reader::exceptions);
		part(json, "registers", &Reader::registers);
		part(json, "privilege", &Reader::privilege);
		if (!json.contains("privilege") && std::ranges::any_of(system.registers, [](const auto& item) {
			    return !item.second.read.empty() || !item.second.write.empty();
		    })) {
			problems->push_back(R"(a register's "privilege" names modes, which need the top level's "privilege" block)");
		}
		part(json, "interrupts", &Reader::interrupts);
		unnumbered();
		part(json, "spaces", &Reader::spaces);
		part(json, "entry", &Reader::entry);
		part(json, "memory", &Reader::topMemory);
		part(json, "models", &Reader::models);
		exceptionsAgain();
		traps();
		cpuNames();
		gdbRegisters();
		return system;
	}

private:
	const LoadedCpu* cpu;
	Problems* problems;
	System system;

	// The top level's `key`, read by `read` if it is there.
	void part(const Json& json, const std::string& key, void (Reader::*read)(const Json&)) {
		if (json.contains(key)) {
			ProblemsAt const scope(*problems, "/" + key);
			(this->*read)(json.at(key));
		}
	}

	void problem(std::string message) { problems->push_back(std::move(message)); }

	void header(const Json& json, const std::string& name) {
		if (!json.contains("machine") || !json.at("machine").is_string()) {
			problem(std::format(R"("machine" must name the machine file it describes, as "machine": "{}")", name));
		} else if (json.at("machine").get<std::string>() != name) {
			problem(std::format(R"("machine" is "{}", but this is the system file of {})",
			                    json.at("machine").get<std::string>(), name));
		}
	}

	// "access": "r" (read-only) or "rw", the default; true for "r".
	bool readOnly(const Json& value, const std::string& context) {
		if (!value.contains("access")) {
			return false;
		}
		const Json& access = value.at("access");
		if (access != "r" && access != "rw") {
			problem(context + R"(: "access" must be "r" (a write leaves it unchanged) or "rw")");
			return false;
		}
		return access == "r";
	}

	// The machine file's register of that name, any case; null for none.
	[[nodiscard]] const Register* cpuRegister(const std::string& name) const {
		auto const found = std::ranges::find_if(cpu->machine.registers, [&](const Register& entry) {
			return upper(entry.name) == upper(name);
		});
		return found == cpu->machine.registers.end() ? nullptr : &*found;
	}

	// A register's width: the machine file's, or regBits.
	[[nodiscard]] int widthOf(const Register* entry) const {
		int const bits = entry != nullptr && entry->bits > 0 ? entry->bits : cpu->machine.description.regBits;
		return bits > 0 ? bits : kMaxBits;
	}

	// "SR" or "SR.SM": a register, or one of its fields; its width, or nothing.
	[[nodiscard]] std::optional<int> target(const std::string& text) const {
		size_t const dot = text.find('.');
		std::string const name = text.substr(0, dot);
		const SystemRegister* entry = findAnyCase(system.registers, name);
		if (entry == nullptr) {
			return upper(name) == "PC" && dot == std::string::npos ? std::optional(widthOf(nullptr)) : std::nullopt;
		}
		if (dot == std::string::npos) {
			return entry->bits;
		}
		auto const found = entry->fields.find(text.substr(dot + 1));
		if (found == entry->fields.end()) {
			return std::nullopt;
		}
		return found->second.hi - found->second.lo + 1;
	}

	// "debug"'s GDB registers that the machine file doesn't know are this
	// file's (plan 0.3:E18.T18).
	void gdbRegisters() {
		if (!cpu->machine.gdb) {
			return;
		}
		for (const GdbRegister& entry : cpu->machine.gdb->registers) {
			bool const numbered = entry.reg.size() > 1 && (entry.reg.front() == 'R' || entry.reg.front() == 'r') &&
			                      std::ranges::all_of(entry.reg.substr(1), [](char digit) { return digit >= '0' && digit <= '9'; });
			if (upper(entry.reg) != "PC" && !numbered && cpuRegister(entry.reg) == nullptr &&
			    findAnyCase(system.registers, entry.reg) == nullptr) {
				problem(std::format(R"(the machine file's "debug": GDB's '{}' reads '{}', which neither file knows)", entry.name,
				                    entry.reg));
			}
		}
	}

	// An exception's name, raised by `raiser`.
	void raisedBy(const std::string& name, const std::string& raiser, const std::string& context) {
		auto const found = system.exceptions.find(name);
		if (found == system.exceptions.end()) {
			problem(std::format(R"({}: '{}' isn't in "exceptions")", context, name));
		} else if (std::ranges::find(found->second.raisedBy, raiser) == found->second.raisedBy.end()) {
			problem(std::format(R"({}: exception '{}' must list "{}" in its "raisedBy")", context, name, raiser));
		}
	}

	// --- exceptions

	void exceptions(const Json& json) {
		if (!json.is_object()) {
			problem(R"("exceptions" must be an object: each exception by its name)");
			return;
		}
		std::map<int, std::string> numbers;
		for (const auto& [name, value] : json.items()) {
			ProblemsAt const scope(*problems, pointer({"exceptions", name}));
			std::string const context = std::format("exception '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
				continue;
			}
			ExceptionKind const kind = exception(value, context);
			if (auto [other, added] = numbers.emplace(kind.number, name);
			    !added && value.contains("number") && kind.numberByMode.empty()) {
				problem(std::format("{}: number {} is also '{}'s", context, kind.number, other->second));
			}
			system.exceptions[name] = kind;
		}
	}

	ExceptionKind exception(const Json& value, const std::string& context) {
		unknownKeys(value, {"number", "vector", "priority", "pc", "address", "raisedBy"}, context, *problems);
		ExceptionKind kind;
		kind.raisedBy = raiserList(value.value("raisedBy", Json()), context);
		if (!value.contains("number") && kind.raisedBy == std::vector<std::string>{"interrupt"}) {
			kind.fromInterrupt = true; // each interrupt raising it gives its number
		} else if (value.contains("number") && value.at("number").is_object()) {
			kind.numberByMode = numbersByMode(value.at("number"), context);
		} else if (std::optional<int64_t> const number = numberAt(value, "number"); number && *number >= 0) {
			kind.number = static_cast<int>(*number);
		} else {
			problem(context + R"(: "number" must be a whole number from 0, or one for each mode)");
		}
		std::optional<int64_t> const vector = numberAt(value, "vector");
		if (vector && *vector >= 0) {
			kind.vector = static_cast<uint64_t>(*vector);
		} else if (value.contains("vector") && value.at("vector").is_string() && !vector) {
			kind.vectorFrom = value.at("vector").get<std::string>(); // checked once the registers are read
		} else {
			problem(context + R"(: "vector" must be an address, as "0xC00", or the register or field holding it)");
		}
		std::optional<int64_t> const priority = numberAt(value, "priority");
		if (!priority || *priority < 1) {
			problem(context + R"(: "priority" must be a whole number from 1, 1 taken first)");
		} else {
			kind.priority = static_cast<int>(*priority);
		}
		kind.pc = value.value("pc", "");
		if (kind.pc != "this" && kind.pc != "next") {
			problem(context + R"(: "pc" must be "this" or "next": the PC it saves)");
		}
		kind.address = value.value("address", "");
		if (kind.address != "data" && kind.address != "fetch" && kind.address != "instruction" &&
		    kind.address != "zero" && kind.address != "none") {
			problem(context + R"(: "address" must be "data", "fetch", "instruction", "zero" or "none": what it )"
			                  R"(saves as the address)");
		}
		return kind;
	}

	std::map<std::string, int> numbersByMode(const Json& json, const std::string& context) {
		std::map<std::string, int> numbers;
		for (const auto& [mode, value] : json.items()) {
			std::optional<int64_t> const number = numberOf(value);
			if (!number || *number < 0) {
				problem(std::format(R"({}: "number": mode '{}' must have a whole number from 0)", context, mode));
			} else {
				numbers[mode] = static_cast<int>(*number);
			}
		}
		if (numbers.empty()) {
			problem(context + R"(: "number" by mode must name at least one mode)");
		}
		return numbers;
	}

	// What needs the registers and the modes: a vector in a register, a
	// number by mode.
	void exceptionsAgain() {
		for (const auto& [name, kind] : system.exceptions) {
			ProblemsAt const scope(*problems, pointer({"exceptions", name}));
			if (!kind.vectorFrom.empty() && !target(kind.vectorFrom)) {
				problem(std::format(R"(exception '{}': "vector": '{}' isn't a register or a register's field)", name,
				                    kind.vectorFrom));
			}
			for (const auto& [mode, number] : kind.numberByMode) {
				if (!system.privilege.modes.contains(mode)) {
					problem(std::format(R"(exception '{}': "number": '{}' isn't a mode of "privilege")", name, mode));
				}
			}
		}
	}

	std::vector<std::string> raiserList(const Json& list, const std::string& context) {
		bool const valid = list.is_array() && !list.empty() && std::ranges::all_of(list, [](const Json& raiser) {
			return raiser.is_string() && raisers().contains(raiser.get<std::string>());
		});
		if (!valid) {
			problem(context + R"(: "raisedBy" must list what raises it: trap, decode, privilege, access, memory, interrupt)");
			return {};
		}
		return list.get<std::vector<std::string>>();
	}

	// --- registers

	void registers(const Json& json) {
		if (!json.is_object()) {
			problem(R"("registers" must be an object: each register by its name)");
			return;
		}
		// The machine file's registers in a space are the system file's too.
		for (const Register& entry : cpu->machine.registers) {
			if (!entry.space.empty() || entry.hidden) {
				system.registers[entry.name] = {.space = entry.space, .index = entry.index, .bits = widthOf(&entry)};
			}
		}
		for (const auto& [name, value] : json.items()) {
			ProblemsAt const scope(*problems, pointer({"registers", name}));
			std::string const context = std::format("register '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
			} else if (upper(name) == "PC") {
				resetPc(value, context);
			} else {
				oneRegister(name, value, context);
			}
		}
	}

	// Every CPU's PC: only its reset value, the reset vector.
	void resetPc(const Json& value, const std::string& context) {
		unknownKeys(value, {"reset"}, context, *problems);
		std::optional<int64_t> const reset = numberAt(value, "reset");
		if (!reset || !fits(*reset, widthOf(nullptr))) {
			problem(context + R"(: "reset" must be an address, as "0x100")");
		} else {
			system.resetPc = *reset;
			system.hasResetPc = true;
		}
	}

	void oneRegister(const std::string& name, const Json& value, const std::string& context) {
		unknownKeys(value, {"space", "index", "bits", "fields", "effects", "access", "privilege", "reset"}, context,
		            *problems);
		const Register* inCpu = cpuRegister(name);
		SystemRegister entry = inCpu != nullptr ? cpuPlace(*inCpu, value, context) : systemPlace(value, context);
		if (value.contains("fields")) {
			fields(value.at("fields"), entry, inCpu, context);
		}
		if (value.contains("effects")) {
			entry.effects = effects(value.at("effects"), context);
		}
		if (value.contains("privilege")) {
			privilegeOf(value.at("privilege"), entry, context);
		}
		entry.readOnly = readOnly(value, context);
		if (value.contains("reset")) {
			std::optional<int64_t> const reset = numberOf(value.at("reset"));
			if (!reset || !fits(*reset, entry.bits)) {
				problem(std::format(R"({}: "reset" must be a value of its {} bits)", context, entry.bits));
			} else {
				entry.reset = *reset;
			}
		}
		system.registers[inCpu != nullptr ? inCpu->name : name] = entry;
	}

	// A register of the machine file: its space, index and width are the machine file's.
	SystemRegister cpuPlace(const Register& inCpu, const Json& value, const std::string& context) {
		if (value.contains("space") || value.contains("index") || value.contains("bits")) {
			problem(context + ": the machine file gives its space, index and width");
		}
		system.registers.erase(inCpu.name);
		return {.space = inCpu.space, .index = inCpu.index, .bits = widthOf(&inCpu)};
	}

	// A register only the system file knows: in a space the machine file declares.
	SystemRegister systemPlace(const Json& value, const std::string& context) {
		SystemRegister entry{.space = value.value("space", ""), .systemOnly = true};
		auto const space = cpu->machine.spaces.find(entry.space);
		std::optional<int64_t> const index = numberAt(value, "index");
		if (space == cpu->machine.spaces.end()) {
			problem(context + R"(: not in the machine file, so it needs a "space" the machine file declares)");
		} else if (!index || !fits(*index, space->second.bits)) {
			problem(std::format(R"({}: "index" must be an address in space "{}")", context, entry.space));
		} else {
			entry.index = *index;
		}
		std::optional<int64_t> const bits = numberAt(value, "bits");
		bool const validBits = bits && *bits >= 1 && *bits <= kMaxBits;
		if (value.contains("bits") && !validBits) {
			problem(context + R"(: "bits" must be between 1 and 64)");
		}
		entry.bits = validBits ? static_cast<int>(*bits) : widthOf(nullptr);
		return entry;
	}

	std::vector<std::string> effects(const Json& list, const std::string& context) {
		bool const valid = list.is_array() && std::ranges::all_of(list, [](const Json& effect) {
			return effect.is_string() && effectCatalogue().contains(effect.get<std::string>());
		});
		if (!valid) {
			problem(context + R"(: "effects" must list effects of the catalogue (modeChange, interruptRecheck, )"
			                  R"(jump, zeroClears, levelStatus, timerControl, powerDown, tlbChange, cacheBlock, warl, previousPc))");
			return {};
		}
		return list.get<std::vector<std::string>>();
	}

	// A register's "privilege": the lowest mode that may read it, and write it.
	void privilegeOf(const Json& privilege, SystemRegister& entry, const std::string& context) {
		if (!privilege.is_object()) {
			problem(context + R"(: "privilege" must be {"read": mode, "write": mode})");
			return;
		}
		unknownKeys(privilege, {"read", "write"}, context + R"(: "privilege")", *problems);
		entry.read = privilege.value("read", "");
		entry.write = privilege.value("write", "");
	}

	void fields(const Json& json, SystemRegister& entry, const Register* inCpu, const std::string& context) {
		if (!json.is_object()) {
			problem(context + R"(: "fields" must be an object: each field by its name)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::string const where = std::format("{}: field '{}'", context, name);
			if (!value.is_object()) {
				problem(where + R"(: must be an object, as {"bits": 8, "lsb": 24})");
				continue;
			}
			if (std::optional<SystemField> field = oneField(value, entry.bits, where)) {
				if (inCpu != nullptr) {
					sameAsFlag(*inCpu, name, *field, where);
				}
				entry.fields[name] = std::move(*field);
			}
		}
	}

	std::optional<SystemField> oneField(const Json& value, int registerBits, const std::string& where) {
		unknownKeys(value, {"bits", "lsb", "values", "access", "fixed"}, where, *problems);
		std::optional<int64_t> const bits = numberAt(value, "bits");
		std::optional<int64_t> const lsb = value.contains("lsb") ? numberAt(value, "lsb") : 0;
		if (!bits || !lsb || *bits < 1 || *lsb + *bits > registerBits) {
			problem(std::format(R"({}: "bits" (its width) and "lsb" (its lowest bit, 0 by default) must place it )"
			                    "inside its register's {} bits",
			                    where, registerBits));
			return std::nullopt;
		}
		SystemField field{.hi = static_cast<int>(*lsb + *bits - 1), .lo = static_cast<int>(*lsb)};
		int const width = field.hi - field.lo + 1;
		if (value.contains("values")) {
			field.values = namedValues(value.at("values"), width, where);
		}
		field.readOnly = readOnly(value, where);
		if (value.contains("fixed")) {
			std::optional<int64_t> const fixed = numberOf(value.at("fixed"));
			if (!fixed || !fits(*fixed, width)) {
				problem(std::format(R"({}: "fixed" must fit its {} bits)", where, width));
			} else {
				field.fixed = fixed;
			}
		}
		return field;
	}

	std::map<std::string, int64_t> namedValues(const Json& json, int width, const std::string& where) {
		std::map<std::string, int64_t> values;
		if (!json.is_object()) {
			problem(where + R"(: "values" must be an object: each value by its name)");
			return values;
		}
		for (const auto& [name, number] : json.items()) {
			std::optional<int64_t> const named = numberOf(number);
			if (!named || !fits(*named, width)) {
				problem(std::format("{}: value '{}' must fit its {} bits", where, name, width));
			} else {
				values[name] = *named;
			}
		}
		return values;
	}

	// A field named as a flag of the machine file is the same bit.
	void sameAsFlag(const Register& inCpu, const std::string& name, const SystemField& field, const std::string& where) {
		for (const auto& [flag, bit] : inCpu.flags) {
			if (upper(flag) == upper(name) && (field.hi != bit || field.lo != bit)) {
				problem(std::format("{}: the machine file's flag {} is bit {}", where, flag, bit));
			}
		}
	}

	// --- privilege

	void privilege(const Json& json) {
		if (!json.is_object()) {
			problem(R"("privilege" must be an object: "mode", "modes" and "violation")");
			return;
		}
		unknownKeys(json, {"mode", "modes", "violation", "interruptEnable"}, "privilege", *problems);
		Privilege& result = system.privilege;
		result.mode = json.value("mode", "");
		std::optional<int> const width = target(result.mode);
		if (!width) {
			problem(R"(privilege: "mode" must be a register or a register's field, as "SR.SM")");
		}
		result.modes = modes(json.value("modes", Json()), width);
		result.violation = json.value("violation", "");
		raisedBy(result.violation, "privilege", R"(privilege: "violation")");
		accessModes();
		if (json.contains("interruptEnable")) {
			interruptEnable(json.at("interruptEnable"));
		}
	}

	// Each mode in which an interrupt waits for a field to be set (plan
	// 0.3:E18.T63).
	void interruptEnable(const Json& json) {
		if (!json.is_object()) {
			problem(R"(privilege: "interruptEnable" must be an object: a mode, and the field enabling interrupts in it)");
			return;
		}
		for (const auto& [mode, field] : json.items()) {
			std::string const name = field.is_string() ? field.get<std::string>() : std::string();
			if (!system.privilege.modes.contains(mode)) {
				problem(std::format(R"(privilege: "interruptEnable": '{}' isn't a mode of "modes")", mode));
			} else if (target(name) != 1) {
				problem(std::format(R"(privilege: "interruptEnable": '{}' must be one bit)", name));
			} else {
				system.privilege.interruptEnable[mode] = name;
			}
		}
	}

	std::map<std::string, int64_t> modes(const Json& json, std::optional<int> width) {
		std::map<std::string, int64_t> result;
		if (!json.is_object() || json.empty()) {
			problem(R"(privilege: "modes" must name each mode with its value, as {"user": 0})");
			return result;
		}
		std::set<int64_t> seen;
		for (const auto& [name, value] : json.items()) {
			std::optional<int64_t> const number = numberOf(value);
			if (!number || (width && !fits(*number, *width))) {
				problem(std::format(R"(privilege: mode '{}' must be a value of "mode")", name));
			} else if (!seen.insert(*number).second) {
				problem(std::format("privilege: mode '{}' has another mode's value", name));
			} else {
				result[name] = *number;
			}
		}
		return result;
	}

	// Each register's access names a mode.
	void accessModes() {
		for (const auto& [name, entry] : system.registers) {
			for (const std::string& mode : {entry.read, entry.write}) {
				if (!mode.empty() && !system.privilege.modes.contains(mode)) {
					ProblemsAt const scope(*problems, pointer({"registers", name}));
					problem(std::format(R"(register '{}': "privilege": '{}' isn't a mode of the top level's "privilege")", name, mode));
				}
			}
		}
	}

	// --- interrupts

	void interrupts(const Json& json) {
		if (!json.is_object()) {
			problem(R"("interrupts" must be an object: each of the CPU's interrupt inputs by its name)");
			return;
		}
		std::map<int, std::string> numbers;
		for (const auto& [name, value] : json.items()) {
			ProblemsAt const scope(*problems, pointer({"interrupts", name}));
			std::string const context = std::format("interrupt '{}'", name);
			if (!value.is_object()) {
				problem(context + ": must be an object");
				continue;
			}
			SystemInterrupt const input = oneInterrupt(value, context);
			if (input.number) {
				if (auto [other, added] = numbers.emplace(*input.number, name); !added) {
					problem(std::format("{}: number {} is also '{}'s", context, *input.number, other->second));
				}
			}
			system.interrupts[name] = input;
		}
	}

	SystemInterrupt oneInterrupt(const Json& value, const std::string& context) {
		unknownKeys(value, {"raises", "number", "priority", "enable", "pending", "lines", "timer"}, context, *problems);
		SystemInterrupt input{.raises = value.value("raises", "")};
		raisedBy(input.raises, "interrupt", context + R"(: "raises")");
		input.number = wholeAt(value, "number", 0, context);
		input.priority = wholeAt(value, "priority", 1, context);
		auto const exception = system.exceptions.find(input.raises);
		if (!input.number && exception != system.exceptions.end() && exception->second.fromInterrupt) {
			problem(std::format(R"({}: exception '{}' has no number, so it needs a "number")", context, input.raises));
		}
		if (value.contains("lines")) {
			std::optional<int> const lines = wholeAt(value, "lines", 1, context);
			input.lines = lines.value_or(0);
		}
		input.pending = value.value("pending", "");
		interruptBits(input.pending, input.lines, context + R"(: "pending")");
		const Json& enable = value.value("enable", Json::array());
		if (!enable.is_array() || !std::ranges::all_of(enable, [](const Json& item) { return item.is_string(); })) {
			problem(context + R"(: "enable" must list registers or fields, each set for it to be taken)");
		} else {
			input.enable = enable.get<std::vector<std::string>>();
		}
		for (const std::string& bit : input.enable) {
			interruptBits(bit, input.lines, context + R"(: "enable")");
		}
		if (value.contains("timer")) {
			if (input.lines > 0) {
				problem(context + R"(: a "timer" needs an input without "lines")");
			} else {
				input.timer = timer(value.at("timer"), context + R"(: "timer")");
			}
		}
		return input;
	}

	// A timer in the CPU (plan 0.3:E18.T63): its count, what it is compared
	// with, its mode and its enable.
	std::optional<SystemTimer> timer(const Json& value, const std::string& context) {
		static const std::set<std::string> kModes = {"disabled", "restart", "oneShot", "continuous"};
		bool const shaped = value.is_object() && std::ranges::all_of(std::array{"count", "compare", "mode", "enable"},
		                                                              [&](const char* key) {
			                                                              return value.contains(key) && value.at(key).is_string();
		                                                              });
		if (!shaped) {
			problem(context + R"( must be {"count", "compare", "mode", "enable"}, each a register or field)");
			return std::nullopt;
		}
		unknownKeys(value, {"count", "compare", "mode", "enable"}, context, *problems);
		SystemTimer result{.count = value.at("count").get<std::string>(),
		                   .compare = value.at("compare").get<std::string>(),
		                   .mode = value.at("mode").get<std::string>(),
		                   .enable = value.at("enable").get<std::string>()};
		if (result.count.find('.') != std::string::npos || !target(result.count)) {
			problem(std::format(R"({}: "count": '{}' isn't a register)", context, result.count));
		}
		if (!target(result.compare)) {
			problem(std::format(R"({}: "compare": '{}' isn't a register or a register's field)", context, result.compare));
		}
		if (target(result.enable) != 1) {
			problem(std::format(R"({}: "enable": '{}' must be one bit)", context, result.enable));
		}
		const SystemField* mode = fieldOf(result.mode);
		if (mode == nullptr || mode->values.empty()) {
			problem(std::format(R"({}: "mode": '{}' must be a field naming its values)", context, result.mode));
		} else {
			for (const auto& [name, number] : mode->values) {
				if (!kModes.contains(name)) {
					problem(std::format(R"({}: "mode": '{}' names '{}', which isn't disabled, restart, oneShot or continuous)",
					                    context, result.mode, name));
				}
			}
		}
		return result;
	}

	// "R.F": the field, if there is one.
	[[nodiscard]] const SystemField* fieldOf(const std::string& text) const {
		size_t const dot = text.find('.');
		const SystemRegister* entry = dot == std::string::npos ? nullptr : findAnyCase(system.registers, text.substr(0, dot));
		if (entry == nullptr) {
			return nullptr;
		}
		auto const found = entry->fields.find(text.substr(dot + 1));
		return found == entry->fields.end() ? nullptr : &found->second;
	}

	// An exception with no number of its own is raised by an interrupt.
	void unnumbered() {
		for (const auto& [name, kind] : system.exceptions) {
			if (kind.fromInterrupt && std::ranges::none_of(system.interrupts, [&](const auto& item) {
				    return item.second.raises == name;
			    })) {
				ProblemsAt const scope(*problems, pointer({"exceptions", name}));
				problem(std::format(R"(exception '{}' has no "number", so an interrupt must raise it)", name));
			}
		}
	}

	// `key`, a whole number from `least`, if it is there.
	std::optional<int> wholeAt(const Json& value, const std::string& key, int least, const std::string& context) {
		if (!value.contains(key)) {
			return std::nullopt;
		}
		std::optional<int64_t> const number = numberAt(value, key);
		if (!number || *number < least || *number > std::numeric_limits<int>::max()) {
			problem(std::format(R"({}: "{}" must be a whole number from {})", context, key, least));
			return std::nullopt;
		}
		return static_cast<int>(*number);
	}

	// A pending or enable bit: one bit, or, for an input with lines, a whole
	// register with a bit for each line.
	void interruptBits(const std::string& name, int lines, const std::string& context) {
		std::optional<int> const width = target(name);
		if (!width) {
			problem(std::format("{}: '{}' isn't a register or a register's field", context, name));
		} else if (lines > 0 && name.find('.') == std::string::npos) {
			if (*width < lines) {
				problem(std::format("{}: '{}' must have a bit for each of its {} lines", context, name, lines));
			}
		} else if (*width != 1) {
			problem(std::format("{}: '{}' must be one bit", context, name));
		}
	}

	// --- spaces

	void spaces(const Json& json) {
		if (!json.is_object()) {
			problem(R"("spaces" must be an object: each of the machine file's spaces by its name)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::string const context = std::format(R"(space "{}")", name);
			if (!cpu->machine.spaces.contains(name)) {
				problem(context + ": the machine file declares no such space");
			} else if (!value.is_object()) {
				problem(context + ": must be an object");
			} else {
				system.spaces[name] = oneSpace(value, context);
			}
		}
	}

	SystemSpace oneSpace(const Json& value, const std::string& context) {
		unknownKeys(value, {"unlisted", "accessFromAddress"}, context, *problems);
		SystemSpace space;
		if (value.contains("unlisted")) {
			const Json& unlisted = value.at("unlisted");
			if (unlisted == "ignore") {
				space.ignore = true;
			} else if (std::optional<std::string> trap = trapOf(unlisted)) {
				raisedBy(*trap, "access", context + R"(: "unlisted")");
				space.trap = std::move(*trap);
			} else {
				problem(context + R"(: "unlisted" must be "ignore" or {"trap": exception})");
			}
		}
		if (value.contains("accessFromAddress")) {
			if (value.at("accessFromAddress") == "riscv") {
				space.accessFromAddress = "riscv";
			} else {
				problem(context + R"(: "accessFromAddress" names a rule: "riscv")");
			}
		}
		return space;
	}

	// --- entry

	void entry(const Json& json) {
		if (!json.is_object()) {
			problem(R"("entry" must be an object: "save", "set" and "delaySlot")");
			return;
		}
		unknownKeys(json, {"save", "set", "delaySlot"}, "entry", *problems);
		if (json.contains("save")) {
			save(json.at("save"));
		}
		if (json.contains("set")) {
			set(json.at("set"));
		}
		if (json.contains("delaySlot")) {
			delaySlot(json.at("delaySlot"));
		}
	}

	void save(const Json& json) {
		if (!json.is_object()) {
			problem(R"(entry: "save" must be an object: each register by what it gets)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::string const what = value.is_string() ? value.get<std::string>() : "";
			if (!target(name)) {
				problem(std::format(R"(entry: "save": '{}' isn't a register or a register's field)", name));
			} else if (what == "interrupt" && target(name) != 1) {
				problem(std::format(R"(entry: "save": '{}' gets "interrupt", which must be one bit)", name));
			} else if (what != "pc" && what != "address" && what != "number" && what != "interrupt" && !target(what)) {
				problem(std::format(
				    R"(entry: "save": '{}' gets "pc", "address", "number", "interrupt" or a register or field)", name));
			} else {
				system.entry.save[name] = what;
			}
		}
	}

	void set(const Json& json) {
		if (!json.is_object()) {
			problem(R"(entry: "set" must be an object: each register or field by its value)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::optional<int> const width = target(name);
			std::optional<int64_t> const number = numberOf(value);
			if (!width) {
				problem(std::format(R"(entry: "set": '{}' isn't a register or a register's field)", name));
			} else if (!number || !fits(*number, *width)) {
				problem(std::format(R"(entry: "set": '{}' must get a value of its {} bits)", name, *width));
			} else {
				system.entry.set[name] = *number;
			}
		}
	}

	void delaySlot(const Json& slot) {
		if (!slot.is_object()) {
			problem(R"(entry: "delaySlot" must be {"flag": field, "pc": "jump"})");
			return;
		}
		unknownKeys(slot, {"flag", "pc"}, R"(entry: "delaySlot")", *problems);
		ExceptionEntry& result = system.entry;
		result.delaySlotFlag = slot.value("flag", "");
		if (result.delaySlotFlag.find('.') == std::string::npos || target(result.delaySlotFlag) != 1) {
			problem(R"(entry: "delaySlot": "flag" must be a one-bit field, as "SR.DSX")");
		}
		result.delaySlotPc = slot.value("pc", "");
		if (result.delaySlotPc != "jump") {
			problem(R"(entry: "delaySlot": "pc" must be "jump": the jump's address is saved)");
		}
	}

	// --- memory and models

	void topMemory(const Json& json) { system.misaligned = memory(json, "memory").value_or(Misaligned{}); }

	std::optional<Misaligned> memory(const Json& json, const std::string& context) {
		if (!json.is_object()) {
			problem(context + R"(: must be an object: "misaligned")");
			return std::nullopt;
		}
		unknownKeys(json, {"misaligned"}, context, *problems);
		if (!json.contains("misaligned")) {
			return std::nullopt;
		}
		const Json& misaligned = json.at("misaligned");
		if (misaligned.is_object() && (misaligned.contains("load") || misaligned.contains("store"))) {
			unknownKeys(misaligned, {"load", "store"}, context + R"(: "misaligned")", *problems);
			return Misaligned{.load = oneMisaligned(misaligned.value("load", Json("allow")), context + R"(: "misaligned": "load")"),
			                  .store = oneMisaligned(misaligned.value("store", Json("allow")),
			                                         context + R"(: "misaligned": "store")")};
		}
		std::string const both = oneMisaligned(misaligned, context + R"(: "misaligned")");
		return Misaligned{.load = both, .store = both};
	}

	// "allow" or {"trap": exception}: "allow", or the exception's name.
	std::string oneMisaligned(const Json& value, const std::string& context) {
		if (value == "allow") {
			return "allow";
		}
		if (std::optional<std::string> trap = trapOf(value)) {
			raisedBy(*trap, "memory", context);
			return *trap;
		}
		problem(context + R"( must be "allow" or {"trap": exception}, or {"load": ..., "store": ...})");
		return "allow";
	}

	void models(const Json& json) {
		if (!json.is_object()) {
			problem(R"("models" must be an object: each of the machine file's models by its name)");
			return;
		}
		for (const auto& [name, value] : json.items()) {
			std::string const context = std::format("model '{}'", name);
			if (std::ranges::find(cpu->models, name) == cpu->models.end()) {
				problem(context + ": the machine file has no such model");
				continue;
			}
			if (!value.is_object()) {
				problem(context + ": must be an object");
				continue;
			}
			unknownKeys(value, {"reset", "memory"}, context, *problems);
			SystemModel model;
			if (value.contains("reset")) {
				model.reset = resets(value.at("reset"), context);
			}
			if (value.contains("memory")) {
				model.misaligned = memory(value.at("memory"), context + R"(: "memory")");
			}
			system.models[name] = model;
		}
	}

	std::map<std::string, int64_t> resets(const Json& json, const std::string& context) {
		std::map<std::string, int64_t> result;
		if (!json.is_object()) {
			problem(context + R"(: "reset" must be an object: each register by its value)");
			return result;
		}
		for (const auto& [name, value] : json.items()) {
			std::optional<int> const width = name.find('.') == std::string::npos ? target(name) : std::nullopt;
			std::optional<int64_t> const number = numberOf(value);
			if (!width) {
				problem(std::format(R"({}: "reset": '{}' isn't a register)", context, name));
			} else if (!number || !fits(*number, *width)) {
				problem(std::format(R"({}: "reset": '{}' must be a value of its {} bits)", context, name, *width));
			} else {
				result[name] = *number;
			}
		}
		return result;
	}

	// The machine file's names the system file defines: each form's
	// "privileged" mode, each field its semantics name ("mstatus.MPP").
	void cpuNames() {
		const InstructionSet& isa = cpu->cpu.isa();
		std::set<std::string> fieldNames;
		for (const std::string& mnemonic : isa.mnemonics()) {
			for (const std::string& form : isa.formsOf(mnemonic)) {
				const Encoding* encoding = isa.find(mnemonic, form);
				if (encoding == nullptr) {
					continue;
				}
				if (encoding->privileged && !encoding->privileged->empty() &&
				    !system.privilege.modes.contains(*encoding->privileged)) {
					problem(std::format(R"(the machine file's {}: "privileged": '{}' isn't a mode of "privilege")",
					                    mnemonic, *encoding->privileged));
				}
				if (encoding->semantics) {
					std::string error;
					if (auto const statements = parseSemantics(*encoding->semantics, error)) {
						for (const SemNode& statement : *statements) {
							collectFields(statement, fieldNames);
						}
					}
				}
			}
		}
		for (const std::string& name : fieldNames) {
			if (!target(name)) {
				problem(std::format("the machine file's semantics name '{}', which isn't a field of the system file", name));
			}
		}
	}

	// Each trap(name) of the machine file is an exception raised by "trap".
	void traps() {
		if (system.exceptions.empty()) {
			return;
		}
		ProblemsAt const scope(*problems, "/exceptions");
		for (const std::string& name : trapsOf(*cpu)) {
			raisedBy(name, "trap", std::format("the machine file's trap({})", name));
		}
	}
};

} // namespace

std::string systemPathFor(const std::string& cpuPath) {
	std::filesystem::path const path(cpuPath);
	return (path.parent_path() / (path.stem().string() + ".system.json")).string();
}

System loadSystem(const nlohmann::json& json, const LoadedCpu& cpu, const std::string& name, Problems& problems) {
	System system = Reader(cpu, problems).run(json, name);
	applyModel(system, cpu.model);
	return system;
}

std::optional<System> loadSystemFile(const std::string& cpuPath, const LoadedCpu& cpu, Diagnostics& diagnostics) {
	std::string const path = systemPathFor(cpuPath);
	std::optional<nlohmann::json> const json = readJsonFile(path, "system file", diagnostics);
	if (!json) {
		return std::nullopt;
	}
	Problems problems;
	System system = loadSystem(*json, cpu, std::filesystem::path(cpuPath).stem().string(), problems);
	for (const Problem& problem : problems) {
		diagnostics.configError(problem.message, path);
	}
	return system;
}

} // namespace ptasm
