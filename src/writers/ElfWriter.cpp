#include "ptasm/writers/ElfWriter.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/writers/ObjectWriter.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/writers/Dwarf.h"
#include "ptasm/writers/Labels.h"

#include <array>
#include <bit>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <elf.h>
#include <ios>
#include <map>
#include <optional>
#include <set>
#include <ostream>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using ptasm::isAssemblerLocal;
using ptasm::isHiddenLabel;

constexpr unsigned kBitsPerByte = 8;
constexpr unsigned kByteMask = 0xFF;
constexpr size_t kFirstSectionIndex = 1; // section index of the first section, right after the null section

// ---------------------------------------------------------------------
// The layout, planned once for either class: every section's bytes and
// relocations, the string tables, and the symbols in .symtab order.
// ---------------------------------------------------------------------

struct SectionKind {
    std::uint32_t type;
    std::uint64_t flags;
    std::uint64_t entsize = 0;
};

// Type and flags follow the conventional section name: .text code, .data
// writable, .rodata read-only, .bss writable with no file bytes. Any other
// name (e.g. an ORG_n section) is treated as code.
SectionKind sectionKind(const std::string& name) {
    auto const named = [&name](const std::string& prefix) { return name == prefix || name.starts_with(prefix + "."); };
    std::uint64_t const tls = isTlsSectionName(name) ? std::uint64_t{SHF_TLS} : 0;
    if (isBssSectionName(name)) {
        return {.type = SHT_NOBITS, .flags = SHF_ALLOC | SHF_WRITE | tls};
    }
    if (named(".data") || tls != 0) {
        return {.type = SHT_PROGBITS, .flags = SHF_ALLOC | SHF_WRITE | tls};
    }
    if (!isCodeSectionName(name)) { // .rodata*
        return {.type = SHT_PROGBITS, .flags = SHF_ALLOC};
    }
    return {.type = SHT_PROGBITS, .flags = SHF_ALLOC | SHF_EXECINSTR};
}

// As GAS's .section gave them (plan 0.2:E2.T1), else by the name.
SectionKind sectionKind(const Section& block) {
    if (!block.flags) {
        return sectionKind(block.sectionName);
    }
    SectionKind kind{.type = SHT_PROGBITS, .flags = 0, .entsize = static_cast<std::uint64_t>(block.entsize)};
    if (block.type == "nobits") {
        kind.type = SHT_NOBITS;
    } else if (block.type == "note") {
        kind.type = SHT_NOTE;
    } else if (block.type.empty()) {
        kind.type = sectionKind(block.sectionName).type;
    }
    static const std::map<char, std::uint64_t> kFlags = {
        {'a', SHF_ALLOC}, {'w', SHF_WRITE}, {'x', SHF_EXECINSTR}, {'M', SHF_MERGE}, {'S', SHF_STRINGS},
        {'T', SHF_TLS}};
    for (char const flag : *block.flags) {
        if (auto const found = kFlags.find(flag); found != kFlags.end()) {
            kind.flags |= found->second;
        }
    }
    return kind;
}

// The header's e_machine and e_flags, from the machine file.
struct HeaderIds {
    int machine{};
    uint64_t flags{};
};

struct PlannedSymbol {
    size_t name{}; // .strtab offset
    unsigned bind{};
    unsigned type{};
    std::uint16_t section{}; // st_shndx: its section's ELF index, SHN_ABS, SHN_UNDEF or SHN_COMMON
    int64_t value{};
    int64_t size{};
};

struct PlannedRelocation {
    size_t offset{}; // from its section's start
    size_t symbol{}; // .symtab index; 0 for none (the addend is the target)
    int type{};
    int64_t addend{};
};

struct PlannedSection {
    size_t name{};           // .shstrtab offset
    size_t relocationName{}; // .shstrtab offset of its .rela/.rel section, if it has relocations
    SectionKind kind{};
    std::vector<char> bytes;
    int64_t alignment{};
    std::optional<int64_t> address; // sh_addr: where .ORG put it
    std::vector<PlannedRelocation> relocations;
};

struct ElfLayout {
    bool rel = false; // SHT_REL: addends stored in the fields; else SHT_RELA
    std::vector<PlannedSection> sections; // one per Bom section, in order
    std::vector<char> strtab{'\0'};       // offset 0: the mandatory empty string
    std::vector<char> shstrtab{'\0'};
    std::vector<PlannedSymbol> symbols{PlannedSymbol{}}; // entry 0: the mandatory null symbol
    std::map<size_t, size_t> sectionSymbols;              // ELF section index -> its STT_SECTION symbol
    size_t localSymbols{};                               // sh_info: one past the last local
    size_t symtabName{};
    size_t strtabName{};
    size_t shstrtabName{};
};

size_t addString(std::vector<char>& table, const std::string& text) {
    size_t const offset = table.size();
    table.insert(table.end(), text.begin(), text.end());
    table.push_back('\0');
    return offset;
}

// A relocation names a section symbol in place of a local one: `symbol`
// "\x01" then the section's index (no name can start with that byte).
constexpr char kSectionTarget = '\x01';

std::string sectionTarget(size_t block) { return std::string(1, kSectionTarget) + std::to_string(block); }

std::optional<size_t> targetSection(const std::string& symbol) {
    if (symbol.empty() || symbol.front() != kSectionTarget) {
        return std::nullopt;
    }
    return static_cast<size_t>(std::stoull(symbol.substr(1)));
}

// Each section's relocations, as llvm-mc writes them (plan 0.2:E2.T1): one
// against a symbol defined here and not global is against its section,
// its offset added -- except in a mergeable section with an addend, where
// the linker may move the data the symbol marks, so the symbol stays.
std::vector<std::vector<Relocation>> targetedRelocations(const Bom& bom, std::set<std::string>& keptLocals) {
    std::vector<std::vector<Relocation>> result;
    for (const Section& block : bom.sections) {
        std::vector<Relocation>& relocations = result.emplace_back(sectionRelocations(block));
        for (Relocation& reloc : relocations) {
            std::string const key = bom.symbols.key(reloc.symbol);
            auto const section = bom.symbols.sectionIndex().find(key);
            if (reloc.symbol.empty() || section == bom.symbols.sectionIndex().end() ||
                bom.symbols.globals().contains(key)) {
                continue;
            }
            const Section& target = bom.sections[section->second];
            // A thread-local variable's offset is the linker's, by its own symbol,
            // as GNU as and llvm-mc name it (plan 0.2:E3.A11).
            bool const keep = reloc.namesSymbol || (sectionKind(target).flags & SHF_TLS) != 0 ||
                              ((sectionKind(target).flags & SHF_MERGE) != 0 && reloc.addend != 0);
            if (keep) {
                keptLocals.insert(key);
                continue;
            }
            reloc.addend += bom.symbols.values().at(key) - target.address;
            reloc.symbol = sectionTarget(section->second);
        }
    }
    return result;
}

// Each section's bytes, with every relocated field holding its REL addend
// (or zero, for RELA, whose addend is in the entry). A whole-instruction
// relocation clears just its field's bits.
void placeSections(const Bom& bom, const std::vector<std::vector<Relocation>>& targeted, ElfLayout& layout) {
    for (size_t blockIndex = 0; blockIndex < bom.sections.size(); ++blockIndex) {
        const Section& block = bom.sections[blockIndex];
        PlannedSection section{.kind = sectionKind(block), .alignment = block.alignment};
        ObjectWriter::placeBytes(block, block.address, section.bytes);
        for (const Relocation& reloc : targeted[blockIndex]) {
            if (!reloc.fieldMask.empty()) {
                for (size_t index = 0; index < reloc.fieldMask.size(); ++index) {
                    char& byte = section.bytes.at(reloc.offset + index);
                    byte = static_cast<char>(byte & ~reloc.fieldMask[index]);
                }
                continue;
            }
            ObjectWriter::storeValue(section.bytes, {.offset = reloc.offset, .size = reloc.size},
                                    static_cast<uint64_t>(layout.rel ? reloc.addend : 0), bom.machine.description.byteOrder);
        }
        if (block.isAbsolute) {
            // Linkers place an ET_REL section by their own script; this is
            // for a reader placing it as bin does.
            section.address = block.address;
        }
        if (bom.machine.elf && bom.machine.elf->padSections && section.alignment > 1) {
            auto const alignment = static_cast<size_t>(section.alignment);
            section.bytes.resize((section.bytes.size() + alignment - 1) / alignment * alignment, '\0');
        }
        layout.sections.push_back(std::move(section));
    }
}

// .symtab: locals, then globals (SHT_SYMTAB's sh_info depends on that
// order), then an SHN_UNDEF entry for each relocation target never
// defined here. Returns each symbol's index by its as-written spelling,
// which a linker matches exactly (bom.symbols.values() may be case-folded).
void addCommonsAndUndefined(const Bom& bom, const std::vector<std::vector<Relocation>>& targeted,
                            std::map<std::string, size_t>& index, ElfLayout& layout);

// The machine file's mapping symbol (elf.mappingSymbols, plan 0.2:E2.T2)
// at each code section's first instruction, as RISC-V's GNU as writes
// $xrv32i2p1.
void addMappingSymbols(const Bom& bom, ElfLayout& layout) {
    if (!bom.machine.elf || bom.machine.elf->mappingCode.empty()) {
        return;
    }
    const Elf& elf = *bom.machine.elf;
    std::string name = elf.mappingCode;
    if (!elf.mappingSuffixAttribute.empty() && elf.attributes) {
        auto const tag = elf.attributes->tags.find(elf.mappingSuffixAttribute);
        auto const value = tag != elf.attributes->tags.end() ? bom.attributes.find(tag->second) : bom.attributes.end();
        if (value != bom.attributes.end()) {
            if (const auto* text = std::get_if<std::string>(&value->second)) {
                name += *text;
            }
        }
    }
    for (size_t index = 0; index < bom.sections.size(); ++index) {
        const Section& block = bom.sections[index];
        auto const first = std::ranges::find_if(block.lines, [](const Statement& line) {
            return instructionOf(line) != nullptr && !line.bytes.empty();
        });
        if (first == block.lines.end()) {
            continue;
        }
        layout.symbols.push_back(PlannedSymbol{.name = addString(layout.strtab, name),
                                               .bind = STB_LOCAL,
                                               .type = STT_NOTYPE,
                                               .section = static_cast<std::uint16_t>(kFirstSectionIndex + index),
                                               .value = first->address - block.address});
    }
}

unsigned symbolBinding(const Bom& bom, const std::string& key, bool global) {
    if (!global) {
        return STB_LOCAL;
    }
    return bom.symbols.weaks().contains(key) ? STB_WEAK : STB_GLOBAL;
}

std::map<std::string, size_t> addSymbols(const Bom& bom, const std::set<size_t>& sectionSymbols,
                                         const std::set<std::string>& keptLocals,
                                         const std::vector<std::vector<Relocation>>& targeted, ElfLayout& layout) {
    std::map<std::string, size_t> index;
    if (!bom.fileName.empty()) { // .file: the source's name, first
        layout.symbols.push_back(PlannedSymbol{.name = addString(layout.strtab, bom.fileName),
                                               .bind = STB_LOCAL,
                                               .type = STT_FILE,
                                               .section = SHN_ABS});
    }
    // A section symbol for each section a debug section or a relocation refers to.
    for (size_t const section : sectionSymbols) {
        layout.sectionSymbols[section] = layout.symbols.size();
        layout.symbols.push_back(PlannedSymbol{.bind = STB_LOCAL,
                                               .type = STT_SECTION,
                                               .section = static_cast<std::uint16_t>(section)});
    }
    addMappingSymbols(bom, layout);
    size_t hiddenLabels = 0;
    auto const add = [&](const std::string& key, int64_t address, bool global) {
        auto const display = bom.symbols.displayNames().find(key);
        std::string const& name = display != bom.symbols.displayNames().end() ? display->second : key;
        std::string const shown = isHiddenLabel(name) ? ".Ltmp" + std::to_string(hiddenLabels++) : name;
        static const std::map<std::string, unsigned> kTypes = {
            {"function", STT_FUNC}, {"object", STT_OBJECT}, {"notype", STT_NOTYPE}};
        auto const typed = bom.symbols.types().find(key);
        auto const sized = bom.symbols.sizes().find(key);
        PlannedSymbol symbol{.name = addString(layout.strtab, shown),
                             .bind = symbolBinding(bom, key, global),
                             // Without .type, STT_NOTYPE, as GAS and llvm-mc write it (the user, 2026-11-21).
                             .type = typed != bom.symbols.types().end() ? kTypes.at(typed->second) : unsigned{STT_NOTYPE},
                             .section = SHN_ABS, // a .EQU constant: not section-relative
                             .value = address,
                             .size = sized != bom.symbols.sizes().end() ? sized->second : 0};
        // An ET_REL symbol's value is an offset into its own section.
        if (auto const block = bom.symbols.sectionIndex().find(key); block != bom.symbols.sectionIndex().end()) {
            symbol.section = static_cast<std::uint16_t>(kFirstSectionIndex + block->second);
            symbol.value = address - bom.sections[block->second].address;
            // A label in thread-local storage is STT_TLS, its .type or not, as both write it.
            if ((sectionKind(bom.sections[block->second]).flags & SHF_TLS) != 0) {
                symbol.type = STT_TLS;
            }
        }
        index[name] = layout.symbols.size();
        layout.symbols.push_back(symbol);
    };
    for (const auto& [key, address] : bom.symbols.values()) {
        bool const unneeded = isAssemblerLocal(bom.symbols.displayName(key)) && !keptLocals.contains(key);
        if (!bom.symbols.globals().contains(key) && !unneeded) {
            add(key, address, false);
        }
    }
    layout.localSymbols = layout.symbols.size();
    for (const auto& [key, address] : bom.symbols.values()) {
        if (bom.symbols.globals().contains(key)) {
            add(key, address, true);
        }
    }
    addCommonsAndUndefined(bom, targeted, index, layout);
    return index;
}

// .comm symbols, allocated by the linker (st_value is the alignment);
// then each name referenced but never defined here (a call to another
// file's function): global, of unknown type, for the linker to resolve.
void addCommonsAndUndefined(const Bom& bom, const std::vector<std::vector<Relocation>>& targeted,
                            std::map<std::string, size_t>& index, ElfLayout& layout) {
    for (const auto& [key, common] : bom.symbols.commons()) {
        std::string const name = bom.symbols.displayName(key);
        index[name] = layout.symbols.size();
        layout.symbols.push_back(PlannedSymbol{.name = addString(layout.strtab, name),
                                               .bind = STB_GLOBAL,
                                               .type = STT_OBJECT,
                                               .section = SHN_COMMON,
                                               .value = common.align,
                                               .size = common.size});
    }
    for (const std::vector<Relocation>& relocations : targeted) {
        for (const Relocation& reloc : relocations) {
            if (reloc.symbol.empty() || targetSection(reloc.symbol) || index.contains(reloc.symbol) ||
                bom.symbols.commons().contains(bom.symbols.key(reloc.symbol))) {
                continue;
            }
            index[reloc.symbol] = layout.symbols.size();
            layout.symbols.push_back(PlannedSymbol{.name = addString(layout.strtab, reloc.symbol),
                                                   .bind = symbolBinding(bom, bom.symbols.key(reloc.symbol), true),
                                                   .type = STT_NOTYPE,
                                                   .section = SHN_UNDEF});
        }
    }
    // A name made weak but never defined nor referenced is written all the same, as llvm-mc does.
    for (const std::string& key : bom.symbols.weaks()) {
        std::string const name = bom.symbols.displayName(key);
        if (index.contains(name) || bom.symbols.values().contains(key) || bom.symbols.commons().contains(key)) {
            continue;
        }
        index[name] = layout.symbols.size();
        layout.symbols.push_back(PlannedSymbol{.name = addString(layout.strtab, name),
                                               .bind = STB_WEAK,
                                               .type = STT_NOTYPE,
                                               .section = SHN_UNDEF});
    }
}

void addRelocations(const std::vector<std::vector<Relocation>>& targeted,
                    const std::map<std::string, size_t>& symbolIndex, ElfLayout& layout) {
    for (size_t index = 0; index < targeted.size(); ++index) {
        for (const Relocation& reloc : targeted[index]) {
            size_t symbol = 0;
            if (std::optional<size_t> const section = targetSection(reloc.symbol)) {
                symbol = layout.sectionSymbols.at(kFirstSectionIndex + *section);
            } else if (!reloc.symbol.empty()) {
                auto const found = symbolIndex.find(reloc.symbol);
                if (found == symbolIndex.end()) {
                    continue; // addSymbols gave every target an entry
                }
                symbol = found->second;
            }
            layout.sections[index].relocations.push_back(PlannedRelocation{
                .offset = reloc.offset, .symbol = symbol, .type = reloc.type.value_or(0), .addend = reloc.addend});
        }
    }
}

// .shstrtab: the sections' names, the three tables', then each relocation
// section's, in section order.
void nameSections(const std::vector<std::string>& names, ElfLayout& layout) {
    for (size_t index = 0; index < names.size(); ++index) {
        layout.sections[index].name = addString(layout.shstrtab, names[index]);
    }
    layout.symtabName = addString(layout.shstrtab, ".symtab");
    layout.strtabName = addString(layout.shstrtab, ".strtab");
    layout.shstrtabName = addString(layout.shstrtab, ".shstrtab");
    for (size_t index = 0; index < names.size(); ++index) {
        if (layout.sections[index].relocations.empty()) {
            continue;
        }
        // ".rela" + ".text", but ".rela." + "ORG_0".
        const std::string& name = names[index];
        std::string relocationName = layout.rel ? ".rel" : ".rela";
        if (!name.starts_with('.')) {
            relocationName += '.';
        }
        layout.sections[index].relocationName = addString(layout.shstrtab, relocationName + name);
    }
}

// The relocation type for an absolute field of `size` bytes ("addr32").
std::optional<int> absoluteType(const Machine& machine, int size) {
    if (!machine.elf) {
        return std::nullopt;
    }
    auto const found = machine.elf->relocations.find("addr" + std::to_string(size * static_cast<int>(kBitsPerByte)));
    return found == machine.elf->relocations.end() ? std::nullopt : std::optional<int>(found->second);
}

// The relocation type for a PC-relative field of `size` bytes ("pcrel32").
std::optional<int> pcrelType(const Machine& machine, int size) {
    if (!machine.elf) {
        return std::nullopt;
    }
    auto const found = machine.elf->relocations.find("pcrel" + std::to_string(size * static_cast<int>(kBitsPerByte)));
    return found == machine.elf->relocations.end() ? std::nullopt : std::optional<int>(found->second);
}

// .ident's lines, then `ident` if any, as .comment: each NUL-terminated,
// after a NUL.
void addComment(const Bom& bom, const std::string& ident, ElfLayout& layout, std::vector<std::string>& names) {
    if (bom.idents.empty() && ident.empty()) {
        return;
    }
    PlannedSection comment{.kind = {.type = SHT_PROGBITS, .flags = SHF_MERGE | SHF_STRINGS, .entsize = 1},
                           .bytes = {'\0'},
                           .alignment = 1};
    for (const std::string& line : bom.idents) {
        comment.bytes.insert(comment.bytes.end(), line.begin(), line.end());
        comment.bytes.push_back('\0');
    }
    if (!ident.empty()) {
        comment.bytes.insert(comment.bytes.end(), ident.begin(), ident.end());
        comment.bytes.push_back('\0');
    }
    names.emplace_back(".comment");
    layout.sections.push_back(std::move(comment));
}

// .attribute's section (plan 0.2:E2.T2), as GNU as writes it: 'A', then
// one vendor subsection holding a file subsection, each led by its
// length, and the attributes by tag, a number as ULEB128 and a string
// NUL-terminated; a number 0, the default, left out.
void addAttributes(const Bom& bom, ElfLayout& layout, std::vector<std::string>& names) {
    if (bom.attributes.empty() || !bom.machine.elf || !bom.machine.elf->attributes) {
        return;
    }
    const Elf::Attributes& described = *bom.machine.elf->attributes;
    constexpr unsigned kLow7 = 0x7f;
    constexpr unsigned kMore = 0x80;
    constexpr int kLebBits = 7;
    constexpr char kFormat = 'A';
    constexpr int kTagFile = 1;
    constexpr int kLength = 4;
    std::vector<char> attributes;
    auto const uleb = [&](uint64_t value) {
        for (bool more = true; more;) {
            auto const byte = static_cast<unsigned>(value & kLow7);
            value >>= kLebBits;
            more = value != 0;
            attributes.push_back(static_cast<char>(more ? byte | kMore : byte));
        }
    };
    for (const auto& [tag, value] : bom.attributes) {
        if (const auto* number = std::get_if<uint64_t>(&value)) {
            if (*number != 0) {
                uleb(static_cast<uint64_t>(tag));
                uleb(*number);
            }
        } else {
            uleb(static_cast<uint64_t>(tag));
            const auto& text = std::get<std::string>(value);
            attributes.insert(attributes.end(), text.begin(), text.end());
            attributes.push_back('\0');
        }
    }
    ByteOrder const order = bom.machine.description.byteOrder;
    auto const length = [&](std::vector<char>& bytes, size_t value) {
        std::vector<char> field(kLength);
        ObjectWriter::storeValue(field, {.offset = 0, .size = kLength}, value, order);
        bytes.insert(bytes.end(), field.begin(), field.end());
    };
    std::vector<char> file{static_cast<char>(kTagFile)};
    length(file, 1 + kLength + attributes.size());
    file.insert(file.end(), attributes.begin(), attributes.end());
    std::vector<char> vendor;
    length(vendor, kLength + described.vendor.size() + 1 + file.size());
    vendor.insert(vendor.end(), described.vendor.begin(), described.vendor.end());
    vendor.push_back('\0');
    vendor.insert(vendor.end(), file.begin(), file.end());
    PlannedSection section{.kind = {.type = static_cast<std::uint32_t>(described.type), .flags = 0},
                           .bytes = {kFormat},
                           .alignment = 1};
    section.bytes.insert(section.bytes.end(), vendor.begin(), vendor.end());
    names.push_back(described.section);
    layout.sections.push_back(std::move(section));
}

// GNU as's empty .text, .data and .bss, where the source has none (the
// machine file's elf.defaultSections); otherwise, for a source with no
// section at all, llvm-mc's empty .text (plan 0.2:E4.A13).
void addDefaultSections(const Bom& bom, ElfLayout& layout, std::vector<std::string>& names) {
    bool const gnu = bom.machine.elf && bom.machine.elf->defaultSections;
    if (!gnu && !bom.sections.empty()) {
        return;
    }
    for (const char* name : gnu ? std::vector<const char*>{".text", ".data", ".bss"} : std::vector<const char*>{".text"}) {
        if (std::ranges::find(names, name) != names.end()) {
            continue;
        }
        Section const empty{.sectionName = name};
        layout.sections.push_back(PlannedSection{.kind = sectionKind(empty), .alignment = 1});
        names.emplace_back(name);
    }
}

// -g's sections after the Bom's: their bytes, and a relocation against a
// section symbol for each reference (REL keeps the addend in the field).
void addDebugSections(const Bom& bom, std::vector<DebugSection> debugSections, ElfLayout& layout,
                      std::vector<std::string>& names) {
    size_t const first = layout.sections.size();
    auto const elfIndex = [first](const DebugReference& reference) {
        return kFirstSectionIndex + (reference.target == DebugReference::Target::code ? 0 : first) + reference.index;
    };
    for (DebugSection& debugSection : debugSections) {
        // x86-64's psABI gives .eh_frame a type of its own, as GNU as and llvm-mc write it.
        constexpr int kEmX8664 = 62;
        bool const unwindType = debugSection.name == ".eh_frame" && bom.machine.elf &&
                                bom.machine.elf->eMachine == kEmX8664;
        PlannedSection section{
            .kind = {.type = unwindType ? std::uint32_t{SHT_X86_64_UNWIND} : std::uint32_t{SHT_PROGBITS},
                     .flags = debugSection.allocated ? std::uint64_t{SHF_ALLOC} : std::uint64_t{0}},
            .bytes = std::move(debugSection.bytes),
            .alignment = static_cast<int64_t>(debugSection.alignment)};
        for (const DebugReference& reference : debugSection.references) {
            if (layout.rel) {
                ObjectWriter::storeValue(section.bytes, {.offset = reference.offset, .size = reference.size},
                                        static_cast<uint64_t>(reference.addend), bom.machine.description.byteOrder);
            }
            std::optional<int> const type =
                reference.pcRelative ? pcrelType(bom.machine, reference.size) : absoluteType(bom.machine, reference.size);
            section.relocations.push_back(PlannedRelocation{.offset = reference.offset,
                                                            .symbol = layout.sectionSymbols.at(elfIndex(reference)),
                                                            .type = type.value_or(0),
                                                            .addend = reference.addend});
        }
        names.push_back(debugSection.name);
        layout.sections.push_back(std::move(section));
    }
}

ElfLayout planElf(const Bom& bom, const std::optional<DebugSource>& debug, const std::string& ident) {
    ElfLayout layout;
    layout.rel = bom.machine.elf && bom.machine.elf->relocationFormat == RelocationFormat::rel;
    std::set<std::string> keptLocals;
    std::vector<std::vector<Relocation>> const targeted = targetedRelocations(bom, keptLocals);
    placeSections(bom, targeted, layout);
    std::vector<std::string> names;
    names.reserve(bom.sections.size());
    for (const Section& block : bom.sections) {
        names.push_back(block.sectionName);
    }
    std::vector<DebugSection> debugSections = debug ? buildDwarf(bom, *debug) : std::vector<DebugSection>{};
    for (DebugSection& frames : buildFrames(bom, debugSections.size())) {
        debugSections.push_back(std::move(frames));
    }
    std::set<size_t> sectionSymbols;
    for (const DebugSection& debugSection : debugSections) {
        for (const DebugReference& reference : debugSection.references) {
            sectionSymbols.insert(kFirstSectionIndex +
                                  (reference.target == DebugReference::Target::code ? 0 : bom.sections.size()) +
                                  reference.index);
        }
    }
    for (const std::vector<Relocation>& relocations : targeted) {
        for (const Relocation& reloc : relocations) {
            if (std::optional<size_t> const section = targetSection(reloc.symbol)) {
                sectionSymbols.insert(kFirstSectionIndex + *section);
            }
        }
    }
    std::map<std::string, size_t> const symbolIndex = addSymbols(bom, sectionSymbols, keptLocals, targeted, layout);
    addRelocations(targeted, symbolIndex, layout);
    addDebugSections(bom, std::move(debugSections), layout, names);
    addComment(bom, ident, layout, names); // after the debug sections, whose references count from the Bom's
    addAttributes(bom, layout, names);
    addDefaultSections(bom, layout, names);

    nameSections(names, layout);
    return layout;
}

// ---------------------------------------------------------------------
// Writing the layout with one class's structures.
// ---------------------------------------------------------------------

// What differs between ELFCLASS32 and ELFCLASS64: the structures, their
// field types, and the macros packing st_info and r_info.
template <ElfClass kClass>
struct ElfTypes;

template <>
struct ElfTypes<ElfClass::elf64> {
    using Ehdr = Elf64_Ehdr;
    using Shdr = Elf64_Shdr;
    using Sym = Elf64_Sym;
    using Rel = Elf64_Rel;
    using Rela = Elf64_Rela;
    static constexpr unsigned char kIdentClass = ELFCLASS64;
    static unsigned char symbolInfo(unsigned bind, unsigned type) { return ELF64_ST_INFO(bind, type); }
    static Elf64_Xword relocationInfo(size_t symbol, int type) {
        return ELF64_R_INFO(symbol, static_cast<Elf64_Xword>(type));
    }
};

template <>
struct ElfTypes<ElfClass::elf32> {
    using Ehdr = Elf32_Ehdr;
    using Shdr = Elf32_Shdr;
    using Sym = Elf32_Sym;
    using Rel = Elf32_Rel;
    using Rela = Elf32_Rela;
    static constexpr unsigned char kIdentClass = ELFCLASS32;
    static unsigned char symbolInfo(unsigned bind, unsigned type) { return ELF32_ST_INFO(bind, type); }
    static Elf32_Word relocationInfo(size_t symbol, int type) {
        return ELF32_R_INFO(static_cast<Elf32_Word>(symbol), static_cast<Elf32_Word>(type));
    }
};

// `value`'s bytes in reverse order.
template <typename Value>
Value byteSwapped(Value value) {
    auto bits = static_cast<std::make_unsigned_t<Value>>(value);
    std::make_unsigned_t<Value> swapped = 0;
    for (size_t byte = 0; byte < sizeof(Value); ++byte) {
        swapped = static_cast<std::make_unsigned_t<Value>>((swapped << kBitsPerByte) | (bits & kByteMask));
        bits = static_cast<std::make_unsigned_t<Value>>(bits >> kBitsPerByte);
    }
    return static_cast<Value>(swapped);
}

template <typename Entry>
void appendEntry(std::vector<char>& bytes, const Entry& entry) {
    size_t const start = bytes.size();
    bytes.resize(start + sizeof(entry));
    std::memcpy(&bytes[start], &entry, sizeof(entry));
}

void writeBytes(std::ostream& out, const std::vector<char>& bytes) {
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

template <typename Entry>
void writeRaw(std::ostream& out, const Entry& entry) {
    auto const bytes = std::bit_cast<std::array<char, sizeof(Entry)>>(entry);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// A layout in one class's structures, in one byte order. File order: Ehdr,
// the sections, .symtab, .strtab, .shstrtab, each relocation section in
// section order, then the section headers -- whose order matches: null,
// sections, the three tables, the relocation sections. The section bytes
// are already in the CPU's byte order; every structure field is stored
// in it by set().
template <ElfClass kClass, ByteOrder kOrder>
class ElfImage {
public:
    using Types = ElfTypes<kClass>;

    // Assigns `value` to an ELF field of whatever width this class gives
    // it, in the file's byte order (the host is little-endian).
    template <typename Field, typename Value>
    static void set(Field& field, Value value) {
        field = static_cast<Field>(value);
        if constexpr (kOrder == ByteOrder::big) {
            field = byteSwapped(field);
        }
    }

    explicit ElfImage(const ElfLayout& layout) : layout(&layout) {
        for (const PlannedSymbol& planned : layout.symbols) {
            typename Types::Sym symbol{};
            set(symbol.st_name, planned.name);
            symbol.st_info = Types::symbolInfo(planned.bind, planned.type);
            set(symbol.st_shndx, planned.section);
            set(symbol.st_value, planned.value);
            set(symbol.st_size, planned.size);
            appendEntry(symtab, symbol);
        }
        for (const PlannedSection& section : layout.sections) {
            std::vector<char>& entries = relocations.emplace_back();
            for (const PlannedRelocation& reloc : section.relocations) {
                appendRelocation(entries, reloc);
            }
        }
    }

    void write(std::ostream& out, HeaderIds ids) const {
        std::vector<typename Types::Shdr> const headers = sectionHeaders();
        typename Types::Ehdr const ehdr = fileHeader(ids, headers);
        writeRaw(out, ehdr);
        for (const PlannedSection& section : layout->sections) {
            if (section.kind.type != SHT_NOBITS) {
                writeBytes(out, section.bytes);
            }
        }
        writeBytes(out, symtab);
        writeBytes(out, layout->strtab);
        writeBytes(out, layout->shstrtab);
        for (const std::vector<char>& entries : relocations) {
            writeBytes(out, entries);
        }
        for (const typename Types::Shdr& header : headers) {
            writeRaw(out, header);
        }
    }

private:
    const ElfLayout* layout;
    std::vector<char> symtab;
    std::vector<std::vector<char>> relocations; // serialized entries, per section

    [[nodiscard]] size_t symtabIndex() const { return kFirstSectionIndex + layout->sections.size(); }

    void appendRelocation(std::vector<char>& entries, const PlannedRelocation& reloc) const {
        if (layout->rel) {
            typename Types::Rel entry{};
            set(entry.r_offset, reloc.offset);
            set(entry.r_info, Types::relocationInfo(reloc.symbol, reloc.type));
            appendEntry(entries, entry);
        } else {
            typename Types::Rela entry{};
            set(entry.r_offset, reloc.offset);
            set(entry.r_info, Types::relocationInfo(reloc.symbol, reloc.type));
            set(entry.r_addend, reloc.addend);
            appendEntry(entries, entry);
        }
    }

    [[nodiscard]] size_t fileEnd() const {
        size_t offset = sizeof(typename Types::Ehdr);
        for (const PlannedSection& section : layout->sections) {
            if (section.kind.type != SHT_NOBITS) {
                offset += section.bytes.size();
            }
        }
        offset += symtab.size() + layout->strtab.size() + layout->shstrtab.size();
        for (const std::vector<char>& entries : relocations) {
            offset += entries.size();
        }
        return offset;
    }

    [[nodiscard]] typename Types::Ehdr fileHeader(HeaderIds ids, const std::vector<typename Types::Shdr>& headers) const {
        typename Types::Ehdr ehdr{};
        ehdr.e_ident[EI_MAG0] = ELFMAG0;
        ehdr.e_ident[EI_MAG1] = ELFMAG1;
        ehdr.e_ident[EI_MAG2] = ELFMAG2;
        ehdr.e_ident[EI_MAG3] = ELFMAG3;
        ehdr.e_ident[EI_CLASS] = Types::kIdentClass;
        ehdr.e_ident[EI_DATA] = kOrder == ByteOrder::big ? ELFDATA2MSB : ELFDATA2LSB;
        ehdr.e_ident[EI_VERSION] = EV_CURRENT;
        ehdr.e_ident[EI_OSABI] = ELFOSABI_NONE;
        set(ehdr.e_type, ET_REL);
        set(ehdr.e_machine, ids.machine);
        set(ehdr.e_version, EV_CURRENT);
        set(ehdr.e_flags, ids.flags);
        set(ehdr.e_shoff, fileEnd());
        set(ehdr.e_ehsize, sizeof(typename Types::Ehdr));
        set(ehdr.e_shentsize, sizeof(typename Types::Shdr));
        set(ehdr.e_shnum, headers.size());
        set(ehdr.e_shstrndx, symtabIndex() + 2);
        return ehdr;
    }

    // The sections' headers, from `offset` (just past the Ehdr); returns the
    // offset after their bytes.
    size_t blockHeaders(std::vector<typename Types::Shdr>& headers, size_t offset) const {
        for (size_t index = 0; index < layout->sections.size(); ++index) {
            const PlannedSection& section = layout->sections[index];
            typename Types::Shdr& header = headers[kFirstSectionIndex + index];
            set(header.sh_name, section.name);
            set(header.sh_type, section.kind.type);
            set(header.sh_flags, section.kind.flags);
            set(header.sh_offset, offset);
            set(header.sh_size, section.bytes.size());
            set(header.sh_addralign, section.alignment);
            set(header.sh_entsize, section.kind.entsize);
            if (section.address) {
                set(header.sh_addr, *section.address);
            }
            if (section.kind.type != SHT_NOBITS) {
                offset += section.bytes.size();
            }
        }
        return offset;
    }

    size_t tableHeaders(std::vector<typename Types::Shdr>& headers, size_t offset) const {
        typename Types::Shdr& symtabHeader = headers[symtabIndex()];
        set(symtabHeader.sh_name, layout->symtabName);
        set(symtabHeader.sh_type, SHT_SYMTAB);
        set(symtabHeader.sh_offset, offset);
        set(symtabHeader.sh_size, symtab.size());
        set(symtabHeader.sh_link, symtabIndex() + 1);
        set(symtabHeader.sh_info, layout->localSymbols);
        set(symtabHeader.sh_addralign, alignof(typename Types::Sym));
        set(symtabHeader.sh_entsize, sizeof(typename Types::Sym));
        offset += symtab.size();
        offset = stringTableHeader(headers[symtabIndex() + 1], layout->strtabName, layout->strtab, offset);
        return stringTableHeader(headers[symtabIndex() + 2], layout->shstrtabName, layout->shstrtab, offset);
    }

    void relocationHeaders(std::vector<typename Types::Shdr>& headers, size_t offset) const {
        bool const rel = layout->rel;
        for (size_t index = 0; index < layout->sections.size(); ++index) {
            if (relocations[index].empty()) {
                continue;
            }
            typename Types::Shdr& header = headers.emplace_back();
            set(header.sh_name, layout->sections[index].relocationName);
            set(header.sh_type, rel ? SHT_REL : SHT_RELA);
            set(header.sh_flags, SHF_INFO_LINK); // sh_info names a section, as GNU as and llvm-mc mark it
            set(header.sh_offset, offset);
            set(header.sh_size, relocations[index].size());
            set(header.sh_link, symtabIndex());
            set(header.sh_info, kFirstSectionIndex + index); // the section these relocations apply to
            set(header.sh_addralign, rel ? alignof(typename Types::Rel) : alignof(typename Types::Rela));
            set(header.sh_entsize, rel ? sizeof(typename Types::Rel) : sizeof(typename Types::Rela));
            offset += relocations[index].size();
        }
    }

    [[nodiscard]] std::vector<typename Types::Shdr> sectionHeaders() const {
        std::vector<typename Types::Shdr> headers(symtabIndex() + 3); // index 0: the null section
        size_t offset = blockHeaders(headers, sizeof(typename Types::Ehdr));
        offset = tableHeaders(headers, offset);
        relocationHeaders(headers, offset);
        return headers;
    }

    static size_t stringTableHeader(typename Types::Shdr& header, size_t name, const std::vector<char>& table,
                                    size_t offset) {
        set(header.sh_name, name);
        set(header.sh_type, SHT_STRTAB);
        set(header.sh_offset, offset);
        set(header.sh_size, table.size());
        set(header.sh_addralign, 1);
        return offset + table.size();
    }
};

// ---------------------------------------------------------------------
// Checks.
// ---------------------------------------------------------------------

// A relocation's target for a message; no symbol means a fixed address.
std::string describeTarget(const std::string& symbol) {
    return symbol.empty() ? "a fixed address" : "'" + symbol + "'";
}

void reportUnrelocatable(const Bom& bom, Diagnostics& diagnostics) {
    for (const Section& block : bom.sections) {
        for (const Statement& line : block.lines) {
            for (const std::string& expression : line.unrelocatableExpressions) {
                diagnostics.error(line.lineNumber, "'" + expression +
                                                       "' can't be one relocation: -f elf allows one label plus or "
                                                       "minus constants");
            }
        }
    }
}

// A 16-bit instruction's split field with no relocation type (RISC-V's c.j).
bool shortAndSplit(const Statement& line, const Relocation& reloc) {
    return !reloc.type && !reloc.aligned && line.bytes.size() == 2;
}

void reportMissingTypes(const Bom& bom, Diagnostics& diagnostics) {
    for (const Section& block : bom.sections) {
        for (const Statement& line : block.lines) {
            for (const Relocation& reloc : line.relocations) {
                if (!reloc.type && !shortAndSplit(line, reloc)) { // reportUnaligned reports it
                    std::string message = "a '" + reloc.kind + "' field (source line " + std::to_string(line.lineNumber);
                    message += R"() needs a relocation, but "elf"."relocations" has no type for ')" + reloc.kind + "'";
                    diagnostics.configError(message);
                }
            }
        }
    }
}

// What makes an absolute relocation a PIE's loader can't patch: narrower
// than an address, or in code (which a PIE maps read-only). Empty if
// neither.
std::string pieProblem(const Relocation& reloc, const Section& block, int addressBits) {
    int const bits = reloc.size * static_cast<int>(kBitsPerByte);
    std::string const what = describeTarget(reloc.symbol);
    if (bits < addressBits) {
        return what + " is a " + std::to_string(bits) + "-bit absolute address";
    }
    if (isCodeSectionName(block.sectionName)) {
        return what + " is an absolute address in code ('" + block.sectionName + "')";
    }
    return "";
}

void reportPieUnfriendly(const Bom& bom, Diagnostics& diagnostics) {
    for (const Section& block : bom.sections) {
        for (const Statement& line : block.lines) {
            for (const Relocation& reloc : line.relocations) {
                if (!reloc.absolute || !reloc.aligned) {
                    continue;
                }
                std::string const problem = pieProblem(reloc, block, bom.machine.description.addressBits);
                if (!problem.empty()) {
                    diagnostics.warning(line.lineNumber, problem + "; a PIE can't load it here (link with -no-pie, "
                                                                   "or use a PC-relative form)");
                }
            }
        }
    }
}

// A field naming its own relocation type has nowhere to keep a REL addend.
void reportFieldTypesInRel(const Bom& bom, Diagnostics& diagnostics) {
    if (!bom.machine.elf || bom.machine.elf->relocationFormat == RelocationFormat::rela) {
        return;
    }
    for (const Section& block : bom.sections) {
        for (const Statement& line : block.lines) {
            for (const Relocation& reloc : line.relocations) {
                if (!reloc.fieldMask.empty()) {
                    diagnostics.configError(R"(a field with its own "relocation" type (source line )" +
                                            std::to_string(line.lineNumber) + R"() needs "relocationFormat" "rela")");
                }
            }
        }
    }
}

void reportUnaligned(const Bom& bom, Diagnostics& diagnostics) {
    for (const Section& block : bom.sections) {
        for (const Statement& line : block.lines) {
            for (const Relocation& reloc : line.relocations) {
                if (shortAndSplit(line, reloc)) {
                    diagnostics.error(line.lineNumber, describeTarget(reloc.symbol) +
                                                           " is outside this section, and this 16-bit instruction can't be"
                                                           " relocated yet: use a longer one");
                } else if (!reloc.aligned) {
                    diagnostics.error(line.lineNumber, "the field referring to " + describeTarget(reloc.symbol) +
                                                           " is split or isn't byte-aligned, so -f elf can't relocate it");
                }
            }
        }
    }
}

bool isElf32(const Machine& machine) {
    return machine.elf && machine.elf->elfClass == ElfClass::elf32;
}

// .cfi_*'s relocations (plan 0.2:E4.T3): .eh_frame's pointer to the code
// is PC-relative, 32 bits; .debug_frame's absolute, the address size, and
// its pointer to the CIE 32 bits.
constexpr int kOffsetBytes = 4; // DWARF's 32-bit offsets

void reportFrameTypes(const Bom& bom, Diagnostics& diagnostics) {
    if (bom.frames.empty()) {
        return;
    }
    int const bits = dwarfAddressSize(bom.machine.description.addressBits) * static_cast<int>(kBitsPerByte);
    if (bom.ehFrame && !pcrelType(bom.machine, kOffsetBytes)) {
        diagnostics.configError(R"(.cfi_* needs "elf"."relocations" to give 'pcrel32', for .eh_frame's pointer to )"
                                "the code");
    }
    if (bom.debugFrame) {
        for (int const size : std::set<int>{kOffsetBytes, bits / static_cast<int>(kBitsPerByte)}) {
            if (!absoluteType(bom.machine, size)) {
                diagnostics.configError(R"(.cfi_sections .debug_frame needs "elf"."relocations" to give 'addr)" +
                                        std::to_string(size * static_cast<int>(kBitsPerByte)) + "'");
            }
        }
    }
}

} // namespace

void ElfWriter::checkMachine(const Machine& machine, Diagnostics& diagnostics) const {
    if (!machine.elf) {
        diagnostics.configFatal(R"(has no "elf" block, so -f elf can't be used with this CPU)");
    } else if (machine.elf->eMachine == 0) {
        diagnostics.configWarning(R"(names no "eMachine", so its objects are EM_NONE, which GNU ld and objdump )"
                                  "won't take (the user's guide, \"Choosing an eMachine\")");
    }
}

// Each kind of problem in turn, every line for each.
void ElfWriter::check(const Bom& bom, Diagnostics& diagnostics) const {
    reportUnrelocatable(bom, diagnostics);
    reportMissingTypes(bom, diagnostics);
    if (!isElf32(bom.machine)) {
        reportPieUnfriendly(bom, diagnostics);
    }
    reportUnaligned(bom, diagnostics);
    reportFieldTypesInRel(bom, diagnostics);
    reportFrameTypes(bom, diagnostics);
    if (debug) {
        // -g's offsets are 32-bit, its addresses the CPU's address size.
        std::set<int> const sizes{4, dwarfAddressSize(bom.machine.description.addressBits)};
        for (int const size : sizes) {
            if (!absoluteType(bom.machine, size)) {
                diagnostics.configError(R"(-g needs "elf"."relocations" to give 'addr)" +
                                        std::to_string(size * static_cast<int>(kBitsPerByte)) +
                                        "', the type for a " + std::to_string(size * static_cast<int>(kBitsPerByte)) +
                                        "-bit absolute address");
            }
        }
    }
}

void ElfWriter::write(const Bom& bom, std::ostream& out) const {
    ElfLayout const layout = planElf(bom, debug, ident);
    bool const big = bom.machine.description.byteOrder == ByteOrder::big;
    HeaderIds const ids{.machine = bom.machine.elf ? bom.machine.elf->eMachine : 0,
                        .flags = bom.machine.elf ? bom.machine.elf->eFlags : 0};
    if (isElf32(bom.machine)) {
        big ? ElfImage<ElfClass::elf32, ByteOrder::big>(layout).write(out, ids)
            : ElfImage<ElfClass::elf32, ByteOrder::little>(layout).write(out, ids);
    } else {
        big ? ElfImage<ElfClass::elf64, ByteOrder::big>(layout).write(out, ids)
            : ElfImage<ElfClass::elf64, ByteOrder::little>(layout).write(out, ids);
    }
}
