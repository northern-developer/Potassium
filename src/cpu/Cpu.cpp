#include "ptasm/cpu/Cpu.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/MachineFile.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/Semantics.h"
#include "ptasm/cpu/Abi.h"
#include "ptasm/util/Text.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <map>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using ptasm::upper;

constexpr int kMaxAddressBits = 64; // widest description.addressBits (int64_t addresses)
constexpr int kElfClass32 = 32;     // elf.elfClass values
constexpr int kElfClass64 = 64;


// Reads one required integer key, recording a problem (and leaving
// `dest` untouched) if it's missing or not an integer.
void readInt(const nlohmann::json& json, const char* key, int& dest, const std::string& context, Problems& problems) {
    if (!json.contains(key)) {
        problems.push_back(context + ": missing \"" + key + "\"");
        return;
    }
    if (!json.at(key).is_number_integer()) {
        problems.push_back(context + ": \"" + key + "\" must be an integer");
        return;
    }
    json.at(key).get_to(dest);
}

// "addr", "pcrel", optionally with a width ("pcrel32") and, for pcrel,
// ":call" or ":jump" for a field with that target ("pcrel32:call"); for
// addr, ":signed" for a sign-extended field ("addr32:signed"); or "add"
// and "sub", with a width, the two halves of a label difference in data
// ("add32", "sub32": plan 0.2:E3.A12).
bool isRelocationKey(const std::string& key) {
    std::string_view rest = key;
    auto const digits = [](std::string_view text) {
        return std::ranges::all_of(text, [](char digit) { return digit >= '0' && digit <= '9'; });
    };
    if (!rest.starts_with("addr") && (rest.starts_with("add") || rest.starts_with("sub"))) {
        return digits(rest.substr(std::string_view("add").size()));
    }
    bool const isPcrel = rest.starts_with("pcrel");
    if (!isPcrel && !rest.starts_with("addr")) {
        return false;
    }
    rest.remove_prefix(isPcrel ? std::string_view("pcrel").size() : std::string_view("addr").size());
    for (std::string_view const suffix : {":call", ":jump"}) {
        if (isPcrel && rest.ends_with(suffix)) {
            rest.remove_suffix(suffix.size());
        }
    }
    // A part the source writes after the symbol: "pcrel32:@plt" (plan 0.2:E2.T1).
    if (size_t const part = rest.find(":@"); part != std::string_view::npos && part + 2 < rest.size() &&
                                             std::ranges::all_of(rest.substr(part + 2), [](char letter) {
                                                 return std::isalnum(static_cast<unsigned char>(letter)) != 0;
                                             })) {
        rest.remove_suffix(rest.size() - part);
    }
    if (!isPcrel && rest.ends_with(":signed")) {
        rest.remove_suffix(std::string_view(":signed").size());
    }
    return digits(rest);
}

void readRelocations(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.at("relocations").is_object()) {
        problems.emplace_back(R"(elf: "relocations" must be an object)");
        return;
    }
    for (const auto& [kind, type] : block.at("relocations").items()) {
        // "sequence:call": one relocation for a pseudo-instruction's whole
        // expansion (plan 0.2:E3.T1), named by its becomes alternative.
        bool const sequence = kind.starts_with("sequence:") && kind.size() > std::string_view("sequence:").size();
        if ((!isRelocationKey(kind) && !sequence) || !type.is_number_integer()) {
            problems.push_back(R"(elf: "relocations" keys are "addr" or "pcrel", optionally with a width )"
                               R"(and, for pcrel, ":call" or ":jump" (like "pcrel32:call"), for addr, ":signed", or a part )"
                               R"(written after the symbol (like "pcrel32:@plt"), "add" or "sub" with a width (a label )"
                               R"(difference's pair, like "add32"), or "sequence:" and a name, each mapped to )"
                               R"(an integer type; got ")" +
                               kind + R"(")");
            continue;
        }
        elf.relocations[kind] = type.get<int>();
    }
}

// A label difference's pair (plan 0.2:E3.A12) keeps both addends in its
// entries; REL has nowhere to put them.
void reportPairsInRel(const Elf& elf, Problems& problems) {
    if (elf.relocationFormat != RelocationFormat::rel) {
        return;
    }
    std::string pairs;
    for (const auto& [kind, type] : elf.relocations) {
        if (!kind.starts_with("addr") && (kind.starts_with("add") || kind.starts_with("sub"))) {
            pairs += (pairs.empty() ? "\"" : " and \"") + kind + "\"";
        }
    }
    if (!pairs.empty()) {
        problems.push_back("elf: " + pairs + R"( need "relocationFormat" "rela")");
    }
}

// elf.relocationFormat: "rela" (the default) or "rel".
void readRelocationFormat(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("relocationFormat")) {
        return;
    }
    if (block.at("relocationFormat") == "rela") {
        elf.relocationFormat = RelocationFormat::rela;
    } else if (block.at("relocationFormat") == "rel") {
        elf.relocationFormat = RelocationFormat::rel;
    } else {
        problems.emplace_back(R"(elf: "relocationFormat" must be "rela" or "rel")");
    }
}

// elf.globalJumps: "relocate" (the default) or "resolve".
void readGlobalJumps(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("globalJumps")) {
        return;
    }
    if (block.at("globalJumps") == "relocate") {
        elf.globalJumps = GlobalJumps::relocate;
    } else if (block.at("globalJumps") == "resolve") {
        elf.globalJumps = GlobalJumps::resolve;
    } else {
        problems.emplace_back(R"(elf: "globalJumps" must be "relocate" or "resolve")");
    }
}

void reportUnknownKeys(const nlohmann::json& block, const std::set<std::string>& known, const std::string& context,
                       Problems& problems) {
    for (const auto& [key, value] : block.items()) {
        if (!known.contains(key)) {
            std::string problem = context;
            problem += R"(: unknown key ")";
            problem += key;
            problem += '"';
            problems.push_back(problem);
        }
    }
}

// The "elf" block, optional: what -f elf needs. "elfClass" and
// "relocations" are required in it; "eMachine" (0 if absent),
// "attributes": {"section": ".riscv.attributes", "type": 1879048195,
// "vendor": "riscv", "tags": {"arch": 5, ...}}, all four required.
void readAttributes(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("attributes")) {
        return;
    }
    const nlohmann::json& attributes = block.at("attributes");
    bool const shaped = attributes.is_object() && attributes.contains("section") && attributes.at("section").is_string() &&
                        attributes.contains("type") && attributes.at("type").is_number_integer() &&
                        attributes.contains("vendor") && attributes.at("vendor").is_string() &&
                        attributes.contains("tags") && attributes.at("tags").is_object();
    if (!shaped) {
        problems.emplace_back(R"(elf: "attributes" needs "section" and "vendor" (strings), "type" (the section's )"
                              R"(ELF type) and "tags" (each tag's number by its name))");
        return;
    }
    reportUnknownKeys(attributes, {"section", "type", "vendor", "tags"}, "elf.attributes", problems);
    Elf::Attributes read{.section = attributes.at("section").get<std::string>(),
                         .type = attributes.at("type").get<int>(),
                         .vendor = attributes.at("vendor").get<std::string>()};
    for (const auto& [name, tag] : attributes.at("tags").items()) {
        if (!tag.is_number_integer() || tag.get<int>() < 1) {
            problems.push_back("elf.attributes: tag '" + name + "' must be a number, 1 or more");
            continue;
        }
        read.tags[name] = tag.get<int>();
    }
    elf.attributes = read;
}

// "mappingSymbols": {"code": "$x", "suffixAttribute": "arch"}.
void readMappingSymbols(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("mappingSymbols")) {
        return;
    }
    const nlohmann::json& symbols = block.at("mappingSymbols");
    if (!symbols.is_object() || !symbols.contains("code") || !symbols.at("code").is_string() ||
        (symbols.contains("suffixAttribute") && !symbols.at("suffixAttribute").is_string())) {
        problems.emplace_back(R"(elf: "mappingSymbols" needs "code", the code symbol's name, and optionally )"
                              R"("suffixAttribute", an attribute tag's name)");
        return;
    }
    reportUnknownKeys(symbols, {"code", "suffixAttribute"}, "elf.mappingSymbols", problems);
    elf.mappingCode = symbols.at("code").get<std::string>();
    elf.mappingSuffixAttribute = symbols.value("suffixAttribute", "");
}

// "gotRelocations": [20] (plan 0.2:E2.A5): the relocation types through
// the GOT.
void readGotRelocations(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("gotRelocations")) {
        return;
    }
    const nlohmann::json& types = block.at("gotRelocations");
    bool const shaped = types.is_array() && std::ranges::all_of(types, [](const nlohmann::json& type) {
                            return type.is_number_integer() && type.get<int64_t>() >= 0;
                        });
    if (!shaped) {
        problems.emplace_back(R"(elf: "gotRelocations" is a list of ELF relocation types)");
        return;
    }
    for (const nlohmann::json& type : types) {
        elf.gotRelocations.insert(type.get<int>());
    }
}

// "flags": {"EF_OR1K_NODELAY": {"value": 1, "directive": ".nodelay"}}
// (plan 0.2:E4.A11): e_flags by name; one with neither a directive nor a
// model is always set. A model's flags are set once models are known
// (applyModelFlags).
void readFlags(const nlohmann::json& block, Elf& elf, Problems& problems) {
    if (!block.contains("flags")) {
        return;
    }
    if (!block.at("flags").is_object()) {
        problems.emplace_back(
            R"(elf: "flags" maps each e_flags name to {"value": n, "directive": ".name", "model": "name"})");
        return;
    }
    for (const auto& [name, flag] : block.at("flags").items()) {
        bool const shaped = flag.is_object() && flag.contains("value") && flag.at("value").is_number_integer() &&
                            flag.at("value").get<int64_t>() >= 0 &&
                            (!flag.contains("directive") ||
                             (flag.at("directive").is_string() && flag.at("directive").get<std::string>().starts_with("."))) &&
                            (!flag.contains("model") ||
                             (flag.at("model").is_string() && !flag.at("model").get<std::string>().empty()));
        if (!shaped) {
            problems.push_back("elf.flags: '" + name +
                               R"(' is {"value": a number >= 0, "directive": ".name" and "model": "name", both optional})");
            continue;
        }
        reportUnknownKeys(flag, {"value", "directive", "model"}, "elf.flags." + name, problems);
        Elf::Flag const read{.value = flag.at("value").get<uint64_t>(),
                             .directive = flag.value("directive", ""),
                             .model = flag.value("model", "")};
        if (read.directive.empty() && read.model.empty()) {
            elf.eFlags |= read.value;
        }
        elf.flags[name] = read;
    }
}

// "relocationFormat" and "globalJumps" are optional.
void readElf(const nlohmann::json& json, Machine& dest, Problems& problems) {
    if (!json.contains("elf")) {
        return;
    }
    if (!json.at("elf").is_object()) {
        problems.emplace_back(R"("elf" must be an object)");
        return;
    }
    const nlohmann::json& block = json.at("elf");
    reportUnknownKeys(block,
                      {"eMachine", "elfClass", "relocations", "relocationFormat", "globalJumps", "attributes",
                       "padSections", "defaultSections", "mappingSymbols", "flags", "gotRelocations"},
                      "elf", problems);
    Elf elf;
    if (block.contains("eMachine")) {
        readInt(block, "eMachine", elf.eMachine, "elf", problems);
    }
    int elfClass = kElfClass64;
    readInt(block, "elfClass", elfClass, "elf", problems);
    if (elfClass == kElfClass32) {
        elf.elfClass = ElfClass::elf32;
    } else if (elfClass != kElfClass64) {
        problems.push_back(R"(elf: "elfClass" must be 32 or 64, got )" + std::to_string(elfClass));
    }
    if (block.contains("relocations")) {
        readRelocations(block, elf, problems);
    } else {
        problems.emplace_back(R"(elf: missing "relocations")");
    }
    readRelocationFormat(block, elf, problems);
    reportPairsInRel(elf, problems);
    readGlobalJumps(block, elf, problems);
    readAttributes(block, elf, problems);
    for (auto [key, flag] : {std::pair{"padSections", &elf.padSections}, std::pair{"defaultSections", &elf.defaultSections}}) {
        if (!block.contains(key)) {
            continue;
        }
        if (block.at(key).is_boolean()) {
            *flag = block.at(key).get<bool>();
        } else {
            problems.push_back(std::string("elf: \"") + key + "\" must be true or false");
        }
    }
    readMappingSymbols(block, elf, problems);
    readFlags(block, elf, problems);
    readGotRelocations(block, elf, problems);
    dest.elf = elf;
}

// The "description" block: what the CPU is. regCount, addressBits and
// byteOrder are required; relOffset when the CPU has a pcrel field
// (checked by loadCpu, once the fields are loaded).
void readDescription(const nlohmann::json& json, Description& dest, Problems& problems) {
    if (!json.contains("description") || !json.at("description").is_object()) {
        problems.emplace_back(R"(missing or non-object "description")");
        return;
    }
    const nlohmann::json& block = json.at("description");
    reportUnknownKeys(block, {"regCount", "regBits", "addressBits", "byteOrder", "relOffset"}, "description", problems);
    readInt(block, "regCount", dest.regCount, "description", problems);
    if (block.contains("regBits")) {
        readInt(block, "regBits", dest.regBits, "description", problems);
        if (dest.regBits < 1 || dest.regBits > kMaxAddressBits) {
            problems.emplace_back(R"(description: "regBits" must be between 1 and 64)");
        }
    }
    readInt(block, "addressBits", dest.addressBits, "description", problems);
    if (dest.addressBits < 1 || dest.addressBits > kMaxAddressBits) {
        problems.emplace_back(R"(description: "addressBits" must be between 1 and 64)");
    }
    if (block.contains("byteOrder") && block.at("byteOrder") == "little") {
        dest.byteOrder = ByteOrder::little;
    } else if (block.contains("byteOrder") && block.at("byteOrder") == "big") {
        dest.byteOrder = ByteOrder::big;
    } else {
        problems.emplace_back(R"(description: "byteOrder" must be "little" or "big")");
    }
    if (block.contains("relOffset")) {
        if (block.at("relOffset") == "before") {
            dest.relOffset = RelOffset::before;
        } else if (block.at("relOffset") == "after") {
            dest.relOffset = RelOffset::after;
        } else {
            problems.emplace_back(R"(description: "relOffset" must be "before" or "after")");
        }
    }
}

// ---- The register list (plan 0.2:E1.T1)

// A letter first, then letters, digits and '_' (E1.T1 decision 16).
bool isRegisterName(const std::string& name) {
    return !name.empty() && std::isalpha(static_cast<unsigned char>(name.front())) != 0 &&
           std::ranges::all_of(name, [](char letter) {
               return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_';
           });
}

// R<n>: every CPU's general register n, by number (decision 1).
bool isNumberedName(const std::string& name) {
    return name.size() > 1 && (name.front() == 'R' || name.front() == 'r') &&
           std::ranges::all_of(name.substr(1), [](char digit) { return digit >= '0' && digit <= '9'; });
}

// A flags register's "flags": each flag by its bit.
void readFlags(const nlohmann::json& value, Register& entry, const std::string& context, Problems& problems) {
    if (!value.contains("flags")) {
        return;
    }
    if (!value.at("flags").is_object()) {
        problems.push_back(context + R"(: "flags" must be an object: each flag by its bit)");
        return;
    }
    for (const auto& [flag, bit] : value.at("flags").items()) {
        if (bit.is_number_integer() && bit.get<int64_t>() >= 0 && bit.get<int64_t>() < kMaxAddressBits) {
            entry.flags[flag] = bit.get<int>();
        } else {
            std::string message = context;
            message += ": flag '";
            message += flag;
            message += "' must be a bit number, 0 to 63";
            problems.push_back(message);
        }
    }
}

void readDwarf(const nlohmann::json& value, Register& entry, const std::string& context, Problems& problems) {
    if (!value.contains("dwarf")) {
        return;
    }
    int dwarf = 0;
    readInt(value, "dwarf", dwarf, context, problems);
    if (dwarf < 0) {
        problems.push_back(context + R"(: "dwarf" is a DWARF register number, 0 or more)");
    }
    entry.dwarf = dwarf;
}

void readHidden(const nlohmann::json& value, Register& entry, const std::string& context, Problems& problems) {
    if (!value.contains("hidden")) {
        return;
    }
    if (value.at("hidden").is_boolean()) {
        entry.hidden = value.at("hidden").get<bool>();
    } else {
        problems.push_back(context + R"(: "hidden" must be true or false)");
    }
}

// What reaches a register: a number, a space's address, being the PC, or
// nothing but the semantics (hidden).
void checkReach(const Register& entry, const std::string& context, Problems& problems) {
    if (entry.hidden && (entry.number || !entry.space.empty() || !entry.role.empty())) {
        problems.push_back(context + R"(: a "hidden" register has no "number", "space" or "role": only the )"
                                     R"(semantics and the system file reach it)");
    } else if (!entry.number && entry.space.empty() && entry.role != "pc" && !entry.hidden) {
        problems.push_back(context + R"(: needs a "number", or a "space" and "index", or "role": "pc", or )"
                                     R"("hidden": true)");
    }
}

// The long form's keys, each read into `entry`.
void readRegisterObject(const nlohmann::json& value, Register& entry, const std::string& context,
                        Problems& problems) {
    reportUnknownKeys(value,
                      {"number", "bits", "role", "const", "space", "index", "parent", "lsb", "writes", "alias", "flags",
                       "requires", "dwarf", "hidden"},
                      context, problems);
    readHidden(value, entry, context, problems);
    if (value.contains("requires")) {
        if (value.at("requires").is_string()) {
            entry.required = value.at("requires").get<std::string>();
        } else {
            problems.push_back(context + R"(: "requires" names an optional field, as a string)");
        }
    }
    readFlags(value, entry, context, problems);
    if (value.contains("number")) {
        int number = 0;
        readInt(value, "number", number, context, problems);
        entry.number = number;
    }
    if (value.contains("bits")) {
        readInt(value, "bits", entry.bits, context, problems);
    }
    readDwarf(value, entry, context, problems);
    if (value.contains("index")) {
        readInt(value, "index", entry.index, context, problems);
    }
    if (value.contains("lsb")) {
        readInt(value, "lsb", entry.lsb, context, problems);
    }
    if (value.contains("const")) {
        if (value.at("const").is_number_integer()) {
            entry.constant = value.at("const").get<int64_t>();
        } else {
            problems.push_back(context + R"(: "const" must be an integer)");
        }
    }
    for (auto [key, field] : {std::pair{"role", &entry.role}, std::pair{"space", &entry.space},
                              std::pair{"parent", &entry.parent}, std::pair{"alias", &entry.alias}}) {
        if (value.contains(key)) {
            if (value.at(key).is_string()) {
                *field = value.at(key).get<std::string>();
            } else {
                problems.push_back(context + ": \"" + key + "\" must be a string");
            }
        }
    }
    if (value.contains("writes")) {
        if (value.at("writes") == "merge") {
            entry.writes = Writes::merge;
        } else if (value.at("writes") == "zeroExtend") {
            entry.writes = Writes::zeroExtend;
        } else {
            problems.push_back(context + R"(: "writes" must be "merge" or "zeroExtend")");
        }
    }
}

// One entry's own checks: its name, number, width, role and kind.
void checkRegister(const Register& entry, const Description& description, const std::string& context,
                   Problems& problems) {
    static const std::set<std::string> kRoles = {"pc", "sp", "link", "flags"};
    if (!isRegisterName(entry.name)) {
        problems.push_back(context + ": a register's name is a letter, then letters, digits and '_'");
    } else if (isNumberedName(entry.name) &&
               !(entry.number && std::to_string(*entry.number) == entry.name.substr(1) && entry.alias.empty())) {
        problems.push_back(context + ": R<n> already names general register n on every CPU; an entry named R<n> "
                                     "may only describe register n");
    } else if (upper(entry.name) == "PC" && entry.role != "pc" && entry.alias.empty()) {
        problems.push_back(context + R"(: "PC" is the program counter on every CPU; give it "role": "pc")");
    }
    if (!entry.alias.empty()) {
        return; // its values come from the register it names
    }
    if (entry.number && (*entry.number < 0 || *entry.number >= description.regCount)) {
        problems.push_back(context + ": number " + std::to_string(*entry.number) + " isn't below regCount (" +
                           std::to_string(description.regCount) + ")");
    }
    if (entry.bits < 0 || entry.bits > kMaxAddressBits) {
        problems.push_back(context + R"(: "bits" must be between 1 and 64)");
    }
    if (!entry.role.empty() && !kRoles.contains(entry.role)) {
        problems.push_back(context + R"(: "role" must be one of pc, sp, link, flags)");
    }
    if (!entry.space.empty() && entry.number) {
        problems.push_back(context + R"(: a register in a "space" has an "index" there, not a "number")");
    }
    checkReach(entry, context, problems);
    if (entry.parent.empty() != (entry.writes == Writes::none)) {
        problems.push_back(context + R"(: "parent" and "writes" go together)");
    }
    int const width = entry.bits > 0 ? entry.bits : description.regBits;
    for (const auto& [flag, bit] : entry.flags) {
        std::string message = context;
        message += ": flag '";
        message += flag;
        if (!isRegisterName(flag)) {
            problems.push_back(message + "': a flag's name is a letter, then letters, digits and '_'");
        } else if (width > 0 && bit >= width) {
            message += "' is bit " + std::to_string(bit);
            problems.push_back(message + ", outside its " + std::to_string(width) + " bits");
        }
    }
}

// Each flag's name is no register's, and no other flag's.
void checkFlagNames(const std::vector<Register>& registers, const std::map<std::string, size_t>& byName,
                    Problems& problems) {
    std::map<std::string, std::string> flagOwner;
    for (const Register& entry : registers) {
        if (!entry.alias.empty()) {
            continue;
        }
        ProblemsAt const scope(problems, (nlohmann::json::json_pointer() / "registers" / entry.name).to_string());
        for (const auto& [flag, bit] : entry.flags) {
            std::string const key = upper(flag);
            std::string message = "register '" + entry.name;
            message += "': flag '";
            message += flag;
            if (byName.contains(key)) {
                problems.push_back(message + "' is also a register's name");
            } else if (auto const [owner, added] = flagOwner.emplace(key, entry.name); !added) {
                problems.push_back(message + "' is also a flag of " + owner->second);
            }
        }
    }
}

// Checks across entries: unique names, aliases, parents.
void linkRegisters(std::vector<Register>& registers, Problems& problems) {
    std::map<std::string, size_t> byName;
    auto const scopeOf = [&](const Register& entry) {
        return (nlohmann::json::json_pointer() / "registers" / entry.name).to_string();
    };
    for (size_t index = 0; index < registers.size(); ++index) {
        ProblemsAt const scope(problems, scopeOf(registers[index]));
        if (!byName.emplace(upper(registers[index].name), index).second) {
            problems.push_back("register '" + registers[index].name + "': named twice (names are case-insensitive)");
        }
    }
    auto const find = [&](const std::string& name) -> Register* {
        auto const found = byName.find(upper(name));
        return found == byName.end() ? nullptr : &registers[found->second];
    };
    for (Register& entry : registers) {
        ProblemsAt const scope(problems, scopeOf(entry));
        std::string const context = "register '" + entry.name + "'";
        if (!entry.alias.empty()) {
            const Register* target = find(entry.alias);
            if (target == nullptr || !target->alias.empty()) {
                problems.push_back(context + ": its alias '" + entry.alias + "' isn't a register (or is an alias itself)");
                continue;
            }
            std::string const name = entry.name;
            std::string const alias = entry.alias;
            entry = *target;
            entry.name = name;
            entry.alias = alias;
        }
    }
    checkFlagNames(registers, byName, problems);
    for (const Register& entry : registers) {
        if (entry.parent.empty() || !entry.alias.empty()) {
            continue;
        }
        ProblemsAt const scope(problems, scopeOf(entry));
        const Register* parent = find(entry.parent);
        std::string const context = "register '" + entry.name + "'";
        if (parent == nullptr) {
            problems.push_back(context + ": its parent '" + entry.parent + "' isn't a register");
        } else if (parent->bits > 0 && entry.bits > 0 && entry.lsb + entry.bits > parent->bits) {
            problems.push_back(context + ": bits " + std::to_string(entry.lsb) + " to " +
                               std::to_string(entry.lsb + entry.bits - 1) + " don't fit in " + parent->name);
        }
    }
}

// "registers": each name, its number (short form) or an object.
// "spaces": {"spr": {"bits": 16}}: each register space, declared before
// a register, a form or the semantics names it (plan 0.3:E1.T1).
void readSpaces(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("spaces")) {
        return;
    }
    ProblemsAt const scope(problems, "/spaces");
    if (!json.at("spaces").is_object()) {
        problems.emplace_back(R"("spaces" must be an object: each register space by its name, as "spr": {"bits": 16})");
        return;
    }
    for (const auto& [name, value] : json.at("spaces").items()) {
        std::string const context = "space \"" + name + "\"";
        if (!isRegisterName(name)) {
            problems.push_back(context + ": a space's name is a letter, then letters, digits and '_'");
            continue;
        }
        if (!value.is_object()) {
            problems.push_back(context + R"(: must be an object, as {"bits": 16})");
            continue;
        }
        reportUnknownKeys(value, {"bits"}, context, problems);
        Space space;
        if (value.contains("bits") && value.at("bits").is_number_integer()) {
            space.bits = value.at("bits").get<int>();
        }
        if (space.bits < 1 || space.bits > kMaxAddressBits) {
            problems.push_back(context + R"(: "bits" must be between 1 and 64)");
            continue;
        }
        machine.spaces[name] = space;
    }
}

// Each register in a space names a declared one, at an index that fits it.
void checkSpaces(const Machine& machine, Problems& problems) {
    for (const Register& entry : machine.registers) {
        if (entry.space.empty()) {
            continue;
        }
        ProblemsAt const scope(problems, (nlohmann::json::json_pointer() / "registers" / entry.name).to_string());
        std::string const context = "register '" + entry.name + "'";
        auto const found = machine.spaces.find(entry.space);
        if (found == machine.spaces.end()) {
            problems.push_back(context + ": its space \"" + entry.space + R"(" isn't declared in "spaces")");
        } else if (found->second.bits < kMaxAddressBits && entry.index >= (int64_t{1} << found->second.bits)) {
            problems.push_back(context + ": index " + std::to_string(entry.index) + " doesn't fit the " +
                               std::to_string(found->second.bits) + " bits of space \"" + entry.space + "\"");
        }
    }
}

void readRegisters(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("registers")) {
        return;
    }
    if (!json.at("registers").is_object()) {
        problems.emplace_back(R"("registers" must be an object: each register by its name)");
        return;
    }
    for (const auto& [name, value] : json.at("registers").items()) {
        ProblemsAt const scope(problems, (nlohmann::json::json_pointer() / "registers" / name).to_string());
        std::string const context = "register '" + name + "'";
        Register entry{.name = name};
        if (value.is_number_integer()) {
            entry.number = value.get<int>();
        } else if (value.is_object()) {
            readRegisterObject(value, entry, context, problems);
        } else {
            problems.push_back(context + ": must be its number, or an object");
            continue;
        }
        checkRegister(entry, machine.description, context, problems);
        machine.registers.push_back(std::move(entry));
    }
    linkRegisters(machine.registers, problems);
    for (Register& entry : machine.registers) {
        bool const whole = entry.bits == 0 || entry.bits == machine.description.regBits;
        if (!entry.dwarf && entry.number && entry.space.empty() && entry.parent.empty() && whole) {
            entry.dwarf = entry.number;
        }
    }
}

// Whether `name` is a register the machine file knows: one of its list,
// the PC, or general register n (R<n>, below regCount).
bool knownRegister(const Machine& machine, const std::string& name) {
    std::string const wanted = upper(name);
    if (wanted == "PC") {
        return true;
    }
    if (isNumberedName(name)) {
        return name.size() < 4 && std::stoi(name.substr(1)) < machine.description.regCount;
    }
    return std::ranges::any_of(machine.registers,
                               [&](const Register& entry) { return upper(entry.name) == wanted; });
}

// One of "gdb"'s registers: a name, or {"name": GDB's, "register": what it reads}.
std::optional<GdbRegister> readGdbRegister(const nlohmann::json& value, const Machine& machine, size_t index,
                                           Problems& problems) {
    ProblemsAt const scope(problems, "/debug/gdb/registers/" + std::to_string(index));
    if (value.is_string()) {
        auto const name = value.get<std::string>();
        if (!knownRegister(machine, name)) {
            problems.push_back(R"("gdb": ")" + name +
                               R"(" isn't a register of the list, a general register or "pc": give it as {"name": ")" +
                               name + R"(", "register": ...})");
            return std::nullopt;
        }
        return GdbRegister{.name = name, .reg = name};
    }
    if (!value.is_object() || value.size() != 2 || !value.contains("name") || !value.at("name").is_string() ||
        !value.contains("register") || !value.at("register").is_string() ||
        value.at("name").get<std::string>().empty() || value.at("register").get<std::string>().empty()) {
        problems.emplace_back(R"("gdb": each register is a name, or {"name": GDB's name, "register": the one it reads})");
        return std::nullopt;
    }
    // A register the list doesn't name may be the system file's: checked there.
    return GdbRegister{.name = value.at("name").get<std::string>(), .reg = value.at("register").get<std::string>()};
}

// "debug": what debuggers need; "gdb", GDB's target-description feature and
// its registers in GDB's order (plan 0.3:E18.T18).
void readDebug(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("debug")) {
        return;
    }
    ProblemsAt const scope(problems, "/debug");
    const nlohmann::json& debug = json.at("debug");
    if (!debug.is_object() || debug.size() != 1 || !debug.contains("gdb")) {
        problems.emplace_back(R"("debug" must be an object holding "gdb")");
        return;
    }
    const nlohmann::json& gdb = debug.at("gdb");
    ProblemsAt const inner(problems, "/debug/gdb");
    bool const named = gdb.is_object() && gdb.contains("architecture");
    if (!gdb.is_object() || gdb.size() != (named ? 3U : 2U) || !gdb.contains("feature") ||
        !gdb.at("feature").is_string() || gdb.at("feature").get<std::string>().empty() || !gdb.contains("registers") ||
        !gdb.at("registers").is_array() || gdb.at("registers").empty() ||
        (named && (!gdb.at("architecture").is_string() || gdb.at("architecture").get<std::string>().empty()))) {
        problems.emplace_back(R"("gdb" must be {"feature": its target-description feature, "registers": GDB's )"
                              R"(registers, in its order}, and optionally "architecture", GDB's name for the CPU)");
        return;
    }
    DebugInfo info{.feature = gdb.at("feature").get<std::string>(),
                   .registers = {},
                   .architecture = named ? gdb.at("architecture").get<std::string>() : ""};
    std::set<std::string> names;
    bool good = true;
    for (size_t index = 0; index < gdb.at("registers").size(); ++index) {
        auto entry = readGdbRegister(gdb.at("registers").at(index), machine, index, problems);
        if (!entry) {
            good = false;
            continue;
        }
        if (!names.insert(entry->name).second) {
            problems.push_back(R"("gdb": ")" + entry->name + R"(" is listed twice)");
            good = false;
        }
        info.registers.push_back(std::move(*entry));
    }
    if (good) {
        machine.gdb = std::move(info);
    }
}

// "helpers": each helper the semantics call, with what it reads and
// writes (plan 0.2:E5.T1).
void readHelpers(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("helpers")) {
        return;
    }
    ProblemsAt const scope(problems, "/helpers");
    if (!json.at("helpers").is_object()) {
        problems.emplace_back(R"("helpers" must be an object: each helper by its name)");
        return;
    }
    auto const names = [&](const nlohmann::json& value, const char* key, std::vector<std::string>& out,
                           const std::string& context) {
        if (!value.contains(key) || !value.at(key).is_array() ||
            !std::ranges::all_of(value.at(key), [](const nlohmann::json& name) { return name.is_string(); })) {
            problems.push_back(context + ": \"" + key + "\" must list what it " +
                               (std::string(key) == "uses" ? "reads" : "writes") + " (a list of names, maybe empty)");
            return;
        }
        for (const nlohmann::json& name : value.at(key)) {
            out.push_back(name.get<std::string>());
        }
    };
    for (const auto& [name, value] : json.at("helpers").items()) {
        std::string const context = "helper '" + name + "'";
        if (!value.is_object()) {
            problems.push_back(context + R"(: must be an object with "uses", "defs" and "sideEffects")");
            continue;
        }
        reportUnknownKeys(value, {"uses", "defs", "sideEffects"}, context, problems);
        Helper helper;
        names(value, "uses", helper.uses, context);
        names(value, "defs", helper.defs, context);
        if (value.contains("sideEffects") && !value.at("sideEffects").is_boolean()) {
            problems.push_back(context + R"(: "sideEffects" must be true or false)");
        } else {
            helper.sideEffects = value.value("sideEffects", false);
        }
        machine.helpers[name] = std::move(helper);
    }
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) { return std::tolower(letter); });
    return text;
}

// A table of names to widths ("suffixes", "widths").
void readWidths(const nlohmann::json& block, const std::string& key, std::map<std::string, int>& into,
                const std::string& context, Problems& problems) {
    if (!block.contains(key)) {
        return;
    }
    if (!block.at(key).is_object()) {
        problems.push_back(context + R"(: ")" + key + R"(" must be an object: each name by its width in bits)");
        return;
    }
    for (const auto& [name, width] : block.at(key).items()) {
        if (!width.is_number_integer() || width.get<int>() <= 0) {
            std::string message = context;
            message += R"(: ")";
            message += key;
            message += R"(" ')";
            message += name;
            message += "' must be a width in bits, more than 0";
            problems.push_back(message);
            continue;
        }
        into[lowered(name)] = width.get<int>();
    }
}

// AT&T's names for instructions Intel names otherwise: "cqto": "CQO", or
// with the width a memory operand has: {"as": "MOVSX", "memory": 8}.
void readAliases(const nlohmann::json& block, SyntaxTables& tables, Problems& problems) {
    if (!block.contains("aliases")) {
        return;
    }
    if (!block.at("aliases").is_object()) {
        problems.emplace_back(R"(syntaxes.att: "aliases" must be an object: each AT&T name by the instruction)");
        return;
    }
    for (const auto& [name, value] : block.at("aliases").items()) {
        SyntaxTables::Alias alias;
        if (value.is_string()) {
            alias.as = value.get<std::string>();
        } else if (value.is_object() && value.contains("as") && value.at("as").is_string()) {
            reportUnknownKeys(value, {"as", "memory"}, "syntaxes.att.aliases." + name, problems);
            alias.as = value.at("as").get<std::string>();
            alias.memory = value.value("memory", 0);
        } else {
            problems.push_back("syntaxes.att.aliases: '" + name +
                               R"(' must be an instruction's name, or {"as": name, "memory": width})");
            continue;
        }
        std::ranges::transform(alias.as, alias.as.begin(), [](unsigned char letter) { return std::toupper(letter); });
        tables.attAliases[lowered(name)] = alias;
    }
}

// "nops": ["0x90", "0x66 0x90", ...]: entry n is a NOP n + 1 bytes long.
void readNops(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("nops")) {
        return;
    }
    ProblemsAt const scope(problems, "/nops");
    if (!json.at("nops").is_array()) {
        problems.emplace_back(R"("nops" must be a list: a NOP of 1 byte, then 2, ... each as "0x66 0x90")");
        return;
    }
    for (const nlohmann::json& entry : json.at("nops")) {
        std::vector<std::uint8_t> bytes;
        std::istringstream words(entry.is_string() ? entry.get<std::string>() : std::string());
        for (std::string word; words >> word;) {
            try {
                constexpr int kHexBase = 16;
                bytes.push_back(static_cast<std::uint8_t>(std::stoul(word, nullptr, kHexBase)));
            } catch (const std::exception&) {
                bytes.clear();
                break;
            }
        }
        if (bytes.size() != machine.nops.size() + 1) {
            problems.push_back("\"nops\" entry " + std::to_string(machine.nops.size() + 1) + " must be " +
                               std::to_string(machine.nops.size() + 1) + " bytes, as \"0x66 0x90\"");
            return;
        }
        machine.nops.push_back(std::move(bytes));
    }
}

// "gas": {"word": 32, "align": "power", "dword": 64}: GNU as's directives as the target's port reads them.
void readGas(const nlohmann::json& block, SyntaxTables& tables, Problems& problems) {
    if (!block.is_object()) {
        problems.emplace_back(R"(syntaxes.gas must be an object: "word", "align" and "dword")");
        return;
    }
    reportUnknownKeys(block, {"word", "align", "dword"}, "syntaxes.gas", problems);
    constexpr std::array<int, 3> kWords = {16, 32, 64};
    if (block.contains("word")) {
        if (!block.at("word").is_number_integer() || std::ranges::find(kWords, block.at("word").get<int>()) == kWords.end()) {
            problems.emplace_back(R"(syntaxes.gas: "word" is .word's width in bits: 16, 32 or 64)");
        } else {
            tables.gasWord = block.at("word").get<int>();
        }
    }
    if (block.contains("dword")) {
        if (!block.at("dword").is_number_integer() ||
            std::ranges::find(kWords, block.at("dword").get<int>()) == kWords.end()) {
            problems.emplace_back(R"(syntaxes.gas: "dword" is .dword's width in bits: 16, 32 or 64)");
        } else {
            tables.gasDword = block.at("dword").get<int>();
        }
    }
    if (block.contains("align")) {
        if (block.at("align") == "power") {
            tables.gasAlignPower = true;
        } else if (block.at("align") != "bytes") {
            problems.emplace_back(R"(syntaxes.gas: "align" is "bytes" (.align 4 is 4 bytes) or "power" (.align 2 is 4 bytes))");
        }
    }
}

// "extensions": ["s", "asm"]: the files read in this syntax without -s.
void readExtensions(const nlohmann::json& block, const std::string& syntax, SyntaxTables& tables, Problems& problems) {
    if (!block.contains("extensions")) {
        return;
    }
    const nlohmann::json& list = block.at("extensions");
    bool const valid = list.is_array() && std::ranges::all_of(list, [](const nlohmann::json& entry) {
        return entry.is_string() && !entry.get<std::string>().empty() &&
               entry.get<std::string>().find_first_of("./\\") == std::string::npos;
    });
    if (!valid) {
        problems.push_back("syntaxes." + syntax +
                           R"(: "extensions" must be a list of file extensions without the dot, as "s")");
        return;
    }
    for (const nlohmann::json& entry : list) {
        std::string const extension = entry.get<std::string>();
        auto const [found, added] = tables.extensions.emplace(extension, syntax);
        if (!added && found->second != syntax) {
            problems.push_back(R"(syntaxes: the extension ")" + extension + R"(" is listed under both "att" and "intel")");
        }
    }
}

// "syntaxes": {"att": {"suffixes": ..., "aliases": ...}, "intel": {"widths": ...}, "gas": {...}}.
void readSyntaxes(const nlohmann::json& json, Machine& machine, Problems& problems) {
    if (!json.contains("syntaxes")) {
        return;
    }
    ProblemsAt const scope(problems, "/syntaxes");
    const nlohmann::json& syntaxes = json.at("syntaxes");
    if (!syntaxes.is_object()) {
        problems.emplace_back(R"("syntaxes" must be an object: "att" and "intel")");
        return;
    }
    reportUnknownKeys(syntaxes, {"att", "intel", "gas"}, "syntaxes", problems);
    if (syntaxes.contains("gas")) {
        readGas(syntaxes.at("gas"), machine.syntaxes, problems);
    }
    if (syntaxes.contains("att") && syntaxes.at("att").is_object()) {
        reportUnknownKeys(syntaxes.at("att"), {"suffixes", "aliases", "extensions"}, "syntaxes.att", problems);
        readWidths(syntaxes.at("att"), "suffixes", machine.syntaxes.attSuffixes, "syntaxes.att", problems);
        readAliases(syntaxes.at("att"), machine.syntaxes, problems);
        readExtensions(syntaxes.at("att"), "att", machine.syntaxes, problems);
    }
    if (syntaxes.contains("intel") && syntaxes.at("intel").is_object()) {
        reportUnknownKeys(syntaxes.at("intel"), {"widths", "extensions"}, "syntaxes.intel", problems);
        readWidths(syntaxes.at("intel"), "widths", machine.syntaxes.intelWidths, "syntaxes.intel", problems);
        readExtensions(syntaxes.at("intel"), "intel", machine.syntaxes, problems);
    }
}

// The top-level keys: cpuName and maxOperands; the rest are read by
// readDescription, readElf and InstructionSet::load. "$schema" points an
// editor at machines/machine_schema.json; ptasm only checks it's a string.
void readHeader(const nlohmann::json& json, Machine& machine, int& maxOperands, Problems& problems) {
    static const std::set<std::string> kKnownKeys = {"$schema",  "cpuName",     "maxOperands", "description",
                                                     "elf",      "registers",   "fields",      "formats",
                                                     "modes",    "operandSets", "modeSets",    "instructions",
                                                     "semSets",  "helpers",     "abi",
                                                     "operandSemantics", "syntaxes", "nops", "spaces",
                                                     "debug",    "classes"};
    for (const auto& [key, value] : json.items()) {
        if (!kKnownKeys.contains(key)) {
            ProblemsAt const scope(problems, (nlohmann::json::json_pointer() / key).to_string());
            problems.push_back(R"(unknown key ")" + key + R"(")");
        }
    }
    if (json.contains("$schema") && !json.at("$schema").is_string()) {
        problems.emplace_back(R"("$schema" must be a string: the path or URL of the machine file schema)");
    }
    if (json.contains("cpuName") && json.at("cpuName").is_string()) {
        machine.cpuName = json.at("cpuName").get<std::string>();
    } else {
        problems.emplace_back(R"(missing or non-string "cpuName")");
    }
    if (json.contains("maxOperands")) {
        readInt(json, "maxOperands", maxOperands, "machine file", problems);
    }
    if (maxOperands < kMinOperandsLimit || maxOperands > kMaxOperandsLimit) {
        std::string problem = R"("maxOperands" must be between )" + std::to_string(kMinOperandsLimit) + " and ";
        problem += std::to_string(kMaxOperandsLimit) + ", got " + std::to_string(maxOperands) + " -- using 3";
        problems.push_back(problem);
        maxOperands = kDefaultMaxOperands;
    }
}

} // namespace

// The one place allowed to fill a Cpu's private members.
struct CpuLoader {
    static void load(const nlohmann::json& json, LoadedCpu& loaded, Problems& problems) {
        readHeader(json, loaded.machine, loaded.cpu.operandLimit, problems);
        {
            ProblemsAt const scope(problems, "/description");
            readDescription(json, loaded.machine.description, problems);
        }
        {
            ProblemsAt const scope(problems, "/elf");
            readElf(json, loaded.machine, problems);
        }
        readSpaces(json, loaded.machine, problems);
        readRegisters(json, loaded.machine, problems);
        checkSpaces(loaded.machine, problems);
        readHelpers(json, loaded.machine, problems);
        readSyntaxes(json, loaded.machine, problems);
        readNops(json, loaded.machine, problems);
        readDebug(json, loaded.machine, problems);
        std::string link;
        if (json.contains("abi") && json.at("abi").is_object() && json.at("abi").contains("link") &&
            json.at("abi").at("link").is_string()) {
            link = json.at("abi").at("link").get<std::string>();
        }
        ptasm::SemanticsScope const names{.registers = &loaded.machine.registers,
                                          .spaces = &loaded.machine.spaces,
                                          .helpers = &loaded.machine.helpers,
                                          .regCount = loaded.machine.description.regCount,
                                          .link = link,
                                          .regBits = loaded.machine.description.regBits};
        loaded.cpu.instructions.load(json, problems, &names);
        ptasm::readAbi(json, loaded.machine, loaded.cpu.instructions, problems);
        std::string const pcrelField = loaded.cpu.instructions.fieldOfKind(ptasm::Build::pcrel);
        if (!pcrelField.empty() && loaded.machine.description.relOffset == RelOffset::none &&
            !(json.contains("description") && json.at("description").contains("relOffset"))) {
            ProblemsAt const scope(problems, "/description");
            problems.push_back(R"(description: missing "relOffset" ("before" or "after"), needed by pcrel field ')" +
                               pcrelField + "'");
        }
    }
};

namespace {

// The file that wrote the value at `where`, or the nearest value holding
// it; empty for the -m file itself, or with no merged file.
std::string fileOf(const std::string& where, const MachineFile* source) {
    if (source == nullptr || source->files.empty()) {
        return "";
    }
    std::string pointer = where;
    while (!pointer.empty()) {
        if (auto const found = source->origin.find(pointer); found != source->origin.end()) {
            return found->second == source->files.front() ? std::string() : found->second;
        }
        pointer.erase(pointer.rfind('/'));
    }
    return "";
}

// Sets each elf.flags flag whose model was applied; a flag naming a model
// the file doesn't have is a problem. A file loaded without being merged
// (loadCpu) applies no model.
void applyModelFlags(const MachineFile* source, Machine& machine, Problems& problems) {
    if (!machine.elf) {
        return;
    }
    ProblemsAt const scope(problems, "/elf");
    for (const auto& [name, flag] : machine.elf->flags) {
        if (flag.model.empty() || source == nullptr) {
            continue;
        }
        if (std::ranges::find(source->models, flag.model) == source->models.end()) {
            problems.push_back("elf.flags: '" + name + "' names model '" + flag.model +
                               "', which isn't one of the file's models");
        } else if (std::ranges::find(source->applied, flag.model) != source->applied.end()) {
            machine.elf->eFlags |= flag.value;
        }
    }
}

LoadedCpu loadFrom(const nlohmann::json& json, Diagnostics& diagnostics, const MachineFile* source) {
    LoadedCpu loaded;
    Problems problems;
    if (json.is_object()) {
        CpuLoader::load(json, loaded, problems);
        applyModelFlags(source, loaded.machine, problems);
    } else {
        problems.emplace_back("the top level must be an object");
    }
    for (const Problem& problem : problems) {
        if (problem.warning) {
            diagnostics.configWarning(problem.message, fileOf(problem.where, source));
        } else {
            diagnostics.configError(problem.message, fileOf(problem.where, source));
        }
    }
    return loaded;
}

} // namespace

LoadedCpu loadCpu(const nlohmann::json& json, Diagnostics& diagnostics) {
    return loadFrom(json, diagnostics, nullptr);
}

std::optional<LoadedCpu> loadCpuFile(const std::string& path, Diagnostics& diagnostics,
                                     const std::optional<std::string>& model) {
    std::optional<MachineFile> file = readMachineFile(path, diagnostics, model);
    if (!file) {
        return std::nullopt;
    }
    if (file->json.is_object() && !file->json.contains("cpuName")) {
        diagnostics.configFatal(R"(no "cpuName", so this is a fragment, only included by other machine files; )"
                                R"(give -m a file with a "cpuName")");
        return std::nullopt;
    }
    LoadedCpu loaded = loadFrom(file->json, diagnostics, &*file);
    loaded.files = std::move(file->files);
    loaded.history = std::move(file->history);
    loaded.registerHistory = std::move(file->registerHistory);
    loaded.models = std::move(file->models);
    loaded.model = std::move(file->model);
    loaded.json = std::move(file->json);
    return loaded;
}

namespace {

// The register its family is numbered by: a part's parent, its parent's,
// and so on; nothing for the pc or a register in a space.
std::optional<int> familyNumber(const Machine& machine, const Register& entry) {
    const Register* current = &entry;
    for (size_t depth = 0; depth < machine.registers.size() && !current->parent.empty(); ++depth) {
        auto const parent = std::ranges::find_if(machine.registers, [&](const Register& other) {
            return upper(other.name) == upper(current->parent);
        });
        if (parent == machine.registers.end()) {
            break;
        }
        current = &*parent;
    }
    return current->number;
}

std::string joined(std::vector<std::string> names) {
    std::ranges::sort(names, [](const std::string& left, const std::string& right) {
        return upper(left) < upper(right);
    });
    std::string text;
    for (const std::string& name : names) {
        if (!text.empty()) {
            text += ", ";
        }
        text += name;
    }
    return text;
}

// `entries` after `label`, separated by ", " and wrapped at
// kDisplayColumns, each later line indented under the first entry.
std::string wrapped(const std::string& label, const std::vector<std::string>& entries) {
    constexpr std::size_t kDisplayColumns = 80;
    std::string const indent(label.size(), ' ');
    std::string text = label;
    std::size_t column = label.size();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        std::string const entry = entries[index] + (index + 1 < entries.size() ? "," : "");
        if (column > label.size() && column + 1 + entry.size() > kDisplayColumns) {
            text += "\n" + indent;
            column = indent.size();
        } else if (column > label.size()) {
            text += ' ';
            ++column;
        }
        text += entry;
        column += entry.size();
    }
    return text + '\n';
}

// -I's register display (E1.T1 decision 15, E1.A1): the program counter
// first, then each general register with every name in its family,
// wrapped at 80 columns; then each register space on lines of its own,
// by index in hex: "Space csr: 0x001(fflags), ...".
std::string registerDisplay(const Machine& machine) {
    std::vector<std::string> counter;
    std::map<int, std::vector<std::string>> general;
    std::map<std::string, std::map<int, std::vector<std::string>>> spaced;
    for (const Register& entry : machine.registers) {
        if (entry.role == "pc" && !entry.number) {
            if (upper(entry.name) != "PC") {
                counter.push_back(entry.name);
            }
        } else if (!entry.space.empty()) {
            spaced[entry.space][entry.index].push_back(entry.name);
        } else if (std::optional<int> const number = familyNumber(machine, entry)) {
            general[*number].push_back(entry.name);
        }
    }
    std::vector<std::string> entries{"PC(" + joined(counter) + ")"};
    for (int number = 0; number < machine.description.regCount; ++number) {
        entries.push_back("R" + std::to_string(number) + "(" + joined(general[number]) + ")");
    }
    std::string text = wrapped("Registers: ", entries);
    for (const auto& [space, indexes] : spaced) {
        std::size_t const digits = std::format("{:x}", indexes.rbegin()->first).size();
        entries.clear();
        for (const auto& [index, names] : indexes) {
            entries.push_back(std::format("0x{:0{}x}({})", index, digits, joined(names)));
        }
        text += wrapped("Space " + space + ": ", entries);
    }
    return text;
}

// Each alternative's size for one form of a pseudo-instruction, in the
// order they are tried: "4, 4 or 8 bytes".
std::string pseudoSizes(const ptasm::InstructionSet& isa, const ptasm::Pseudo& pseudo, const ptasm::Form& form) {
    std::vector<std::string> sizes;
    for (const ptasm::Pseudo::Alternative& alternative : pseudo.alternatives) {
        if (!ptasm::appliesTo(alternative, form)) {
            continue;
        }
        size_t bytes = 0;
        for (const ptasm::Pseudo::Step& step : alternative.steps) {
            auto const real = step.forms.find(form);
            const ptasm::Encoding* encoding = real != step.forms.end() ? isa.find(step.mnemonic, real->second) : nullptr;
            if (encoding != nullptr) {
                bytes += encoding->bytes.empty() ? static_cast<size_t>(encoding->format.size) : encoding->bytes.size();
            }
        }
        sizes.push_back(std::to_string(bytes));
    }
    std::string text;
    for (size_t index = 0; index < sizes.size(); ++index) {
        if (index > 0) {
            text += index + 1 == sizes.size() ? " or " : ", ";
        }
        text += sizes[index];
    }
    return text + " bytes";
}

} // namespace

void printCpu(const Cpu& cpu, const Machine& machine, bool listForms) {
    // An earlier run in the same process (e.g. another doctest TEST_CASE)
    // may have left std::cout in std::hex mode via the debug dumps -- reset it.
    std::cout << std::dec << "CPU: '" << displayName(machine) << "' supporting " << cpu.isa().formCount()
              << " instruction forms." << '\n';
    if (!machine.registers.empty()) {
        std::cout << registerDisplay(machine);
    }
    if (!listForms) {
        return;
    }
    for (const std::string& mnemonic : cpu.isa().mnemonics()) {
        for (const std::string& form : cpu.isa().formsOf(mnemonic)) {
            std::cout << mnemonic << (form.empty() ? "" : " ") << form << '\n';
        }
    }
    for (const auto& [mnemonic, pseudo] : cpu.isa().pseudos()) {
        for (const ptasm::Form& form : pseudo.forms) {
            std::string const text = ptasm::formText(form);
            std::cout << mnemonic << (text.empty() ? "" : " ") << text << "  -> becomes: "
                      << pseudoSizes(cpu.isa(), pseudo, form) << '\n';
        }
    }
}
