// -f elf: sections, symbols, relocations, ELFCLASS32/REL, the PIE warning.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <elf.h>
#include <fstream>
#include <map>
#include <optional>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "ptasm/assembler/Bom.h"

#include "ptasm/writers/ElfWriter.h"
#include "ptasm/writers/Dwarf.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/Syntax.h"
#include "ptasm/cpu/Machine.h"
#include <nlohmann/json_fwd.hpp>

#include "harness.h"

// SPEC-DIR-48, SPEC-ELF-30
TEST_CASE("elf.weak makes STB_WEAK symbols among the globals, defined or not, in either order with .GLOBAL") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nloc: ADDI R0, R0, 0\n.weak defd\ndefd: ADDI R0, R0, 0\n"
                                 ".weak undef_unref\n.weak undef_unref\n.weak undef_ref\nJAL R1, undef_ref\n"
                                 ".GLOBAL gw\n.weak gw\ngw: ADDI R0, R0, 0\n"
                                 ".weak wg\n.GLOBAL wg\nwg: ADDI R0, R0, 0\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream out;
    ElfWriter().write(bom, out);
    const std::string image = out.str();
    const Elf32_Shdr symtab = elf32Section(image, SHT_SYMTAB);
    const Elf32_Shdr strtab = elf32Section(image, SHT_STRTAB);
    std::map<std::string, Elf32_Sym> byName;
    size_t firstNonLocal = 0;
    for (size_t i = 0; i < symtab.sh_size / sizeof(Elf32_Sym); ++i) {
        const auto sym = readAt<Elf32_Sym>(image, symtab.sh_offset + (i * sizeof(Elf32_Sym)));
        const std::string rest = image.substr(strtab.sh_offset + sym.st_name);
        byName[rest.substr(0, rest.find('\0'))] = sym;
        if (ELF32_ST_BIND(sym.st_info) == STB_LOCAL) {
            firstNonLocal = i + 1;
        }
    }
    CHECK(symtab.sh_info == firstNonLocal);
    for (const char* name : {"defd", "undef_unref", "undef_ref", "gw", "wg"}) {
        CAPTURE(name);
        REQUIRE(byName.contains(name));
        CHECK(ELF32_ST_BIND(byName.at(name).st_info) == STB_WEAK);
    }
    CHECK(ELF32_ST_BIND(byName.at("loc").st_info) == STB_LOCAL);
    CHECK(byName.at("defd").st_shndx != SHN_UNDEF);
    CHECK(byName.at("gw").st_shndx != SHN_UNDEF);
    CHECK(byName.at("wg").st_shndx != SHN_UNDEF);
    CHECK(byName.at("undef_ref").st_shndx == SHN_UNDEF);
    CHECK(byName.at("undef_unref").st_shndx == SHN_UNDEF);
    CHECK(ELF32_ST_TYPE(byName.at("undef_unref").st_info) == STT_NOTYPE);
}

// SPEC-DIR-48
TEST_CASE("elf.weak and .local on one name is an error at the later line, in either order") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".TEXT\n.weak a\n.local a\na: ADDI R0, R0, 0\n", base + "/machines/RV32I.json", diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText.find(":3: error: 'a' can't be both .weak and .local") != std::string::npos);
    diagnosticsText.clear();
    assembleText(".TEXT\n.local b\n.weak b\nb: ADDI R0, R0, 0\n", base + "/machines/RV32I.json", diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText.find(":3: error: 'b' can't be both .weak and .local") != std::string::npos);
}

// SPEC-ELF-11
TEST_CASE("ELFCLASS32 -f elf: absolute labels relocate as addr16 (5), PC-relative ones as pcrel16 (2)") {
    // The ELF32 fixture plus a PC-relative jump.
    nlohmann::json cpu = elf32Cpu();
    cpu["description"]["relOffset"] = "after";
    cpu["elf"]["relocations"]["pcrel16"] = 2;
    cpu.merge_patch(nlohmann::json::parse(R"({
        "fields": { "jmp_op": { "build": "con", "value": "0x3C00", "bits": 16, "lsb": 0 },
                    "rel16":  { "build": "pcrel", "bits": 16, "lsb": 16, "target": "jump" } },
        "instructions": { "JMP": { "forms": { "imm|local|reloc": {
            "size": 4, "fields": ["jmp_op", "rel16"], "from": { "rel16": "op1.num1" } } } } } })"));
    std::string diagnosticsText;
    const Bom bom = assembleText(".EXTERN far\n.ORG 0\nJMP far\nMOV R1, far\n", cpu, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 2);
    CHECK(relocs[0].type == 2);
    CHECK(relocs[0].offset == 2);
    CHECK(relocs[0].addend == -2); // the PC is the end of the instruction, 2 bytes past the field
    CHECK(relocs[1].type == 5);
    CHECK(relocs[1].addend == 0);
}

// SPEC-ELF-16, SPEC-LIM-1
TEST_CASE("A difference of two labels: a constant within a section, a jump table's PC-relative entry, else an error") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nstart: RET\nend: RET\nMOV R0, end - start + 3\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(sectionRelocations(bom.sections.front()).empty());
    // Known after layout, the constant takes the 32-bit form, as llvm-mc's movq $(end-start+3) does.
    CHECK(bom.sections.front().lines.back().bytes == std::vector<std::uint8_t>{0x48, 0xc7, 0xc0, 0x04, 0x00, 0x00, 0x00});
    // A - B with B in the item's own section: PC-relative against A, the
    // slot's distance from B the addend (R_X86_64_PC32 .text + 4, as llvm-mc).
    Bom const table = assembleText(".TEXT\nRET\na: RET\n.DATA\n.LONG 0\nb: .LONG a - b\n",
                                   base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<Relocation> const entries = sectionRelocations(table.sections.back());
    REQUIRE(entries.size() == 1);
    CHECK(entries.front().type == 2); // R_X86_64_PC32
    CHECK(entries.front().offset == 4);
    CHECK(entries.front().symbol == "a");
    CHECK(entries.front().addend == 0); // the slot is b itself; the writer then names .text + 1
    // Two labels added: no one relocation holds them.
    assembleText(".TEXT\na: RET\nc: RET\n.DATA\nb: .LONG a + c\n", base + "/machines/AMD64.json",
                 diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find("can't be one relocation") != std::string::npos);
}

// SPEC-ELF-10
TEST_CASE("A label plus or minus constants becomes one relocation with the constants as its addend") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nTWO .EQU 2\nstart:\n    RET\n    MOV R6, start + 4 - TWO\n",
                                 base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    const Relocation reloc = sectionRelocations(bom.sections.front()).front();
    CHECK(reloc.symbol == "start");
    CHECK(reloc.addend == 2);
}

// SPEC-ELF-18, SPEC-DIAG-7
TEST_CASE("-f elf rejects operands that aren't one label plus constants; other formats compute them") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string source = ".ORG 0\na:\n    AAA\nb:\n    AAA\n    AAD b - a\n    AAD 8 - a\n";
    std::string diagnosticsText;
    // b - a cancels within its section, so it's a constant even in -f elf.
    assembleText(source, base + "/machines/TESTCPU-0.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText ==
          "test.asm:7: error: '8 - a' can't be one relocation: -f elf allows one label plus or minus constants\n");

    const Bom bom = assembleText(source, base + "/machines/TESTCPU-0.json", diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    CHECK(bom.sections.front().lines.at(2).bytes == std::vector<std::uint8_t>{0x0d, 0x00, 0x00, 0x02}); // b - a = 2
}

// SPEC-DIR-7, SPEC-DIR-8, SPEC-ELF-3
TEST_CASE("Conventional section names get the right ELF type and flags; .bss stores no bytes") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n"
                                 "f: MOV R0, 1\n"
                                 "RET\n"
                                 ".DATA\n"
                                 "value: .LONG 7\n"
                                 ".SECTION .rodata\n"
                                 "msg: .ASCII \"hi\"\n"
                                 ".BSS\n"
                                 "buffer: .SPACE 3\n"
                                 "more: .SPACE 8\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream image;
    ElfWriter().write(bom, image);
    const std::map<std::string, SectionHeader> sections = readSectionHeaders(image.str());

    CHECK(sections.at(".text").type == SHT_PROGBITS);
    CHECK(sections.at(".text").flags == (SHF_ALLOC | SHF_EXECINSTR));
    CHECK(sections.at(".data").type == SHT_PROGBITS);
    CHECK(sections.at(".data").flags == (SHF_ALLOC | SHF_WRITE));
    CHECK(sections.at(".rodata").flags == SHF_ALLOC);
    CHECK(sections.at(".bss").type == SHT_NOBITS);
    CHECK(sections.at(".bss").flags == (SHF_ALLOC | SHF_WRITE));
    CHECK(sections.at(".bss").size == 11);
}

// SPEC-DIR-38, SPEC-ELF-4
TEST_CASE(".comment: the source's .ident lines, then ptasm's own line (plan 0.2:E13.A5)") {
    const std::string base = PTASM_SOURCE_DIR;
    const auto comment = [&](const std::string& source, const std::string& ident) -> std::optional<std::string> {
        std::string diagnosticsText;
        const Bom bom = assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
        CHECK(diagnosticsText.empty());
        std::ostringstream image;
        ElfWriter(std::nullopt, ident).write(bom, image);
        const std::map<std::string, SectionHeader> sections = readSectionHeaders(image.str());
        auto const found = sections.find(".comment");
        if (found == sections.end()) {
            return std::nullopt;
        }
        CHECK(found->second.flags == (SHF_MERGE | SHF_STRINGS));
        return image.str().substr(found->second.offset, found->second.size);
    };
    const std::string nul(1, '\0');
    CHECK(comment(".ident \"GCC: 15\"\n.TEXT\nRET\n", "ptasm 9.9") == nul + "GCC: 15" + nul + "ptasm 9.9" + nul);
    CHECK(comment(".TEXT\nRET\n", "ptasm 9.9") == nul + "ptasm 9.9" + nul);
    CHECK(comment(".ident \"GCC: 15\"\n.TEXT\nRET\n", "") == nul + "GCC: 15" + nul);
    CHECK(!comment(".TEXT\nRET\n", "").has_value()); // --no-ident, and no .ident: as GNU as writes it
}

// SPEC-MF-26, SPEC-ELF-1
TEST_CASE("elf.elfClass 32 writes an ELFCLASS32 header") {
    const auto header = readAt<Elf32_Ehdr>(elf32Image(), 0);
    CHECK(header.e_ident[EI_CLASS] == ELFCLASS32);
    CHECK(header.e_ident[EI_DATA] == ELFDATA2LSB);
    CHECK(header.e_type == ET_REL);
    CHECK(header.e_machine == 105); // EM_MSP430
    CHECK(header.e_ehsize == sizeof(Elf32_Ehdr));
    CHECK(header.e_shentsize == sizeof(Elf32_Shdr));
}

// SPEC-ELF-1
TEST_CASE("elf.elfClass 32 writes Elf32_Sym and Elf32_Rela entries") {
    const std::string image = elf32Image();
    const Elf32_Shdr symtab = elf32Section(image, SHT_SYMTAB);
    CHECK(symtab.sh_entsize == sizeof(Elf32_Sym));
    const Elf32_Shdr rela = elf32Section(image, SHT_RELA);
    CHECK(rela.sh_entsize == sizeof(Elf32_Rela));
    REQUIRE(rela.sh_size == 2 * sizeof(Elf32_Rela));
    const auto first = readAt<Elf32_Rela>(image, rela.sh_offset);
    const auto second = readAt<Elf32_Rela>(image, rela.sh_offset + sizeof(Elf32_Rela));
    CHECK(first.r_offset == 2);             // MOV's immediate word
    CHECK(ELF32_R_TYPE(first.r_info) == 5); // R_MSP430_16_BYTE
    CHECK(second.r_offset == 6);            // CALL's target word
    const auto puts = readAt<Elf32_Sym>(image, symtab.sh_offset + (ELF32_R_SYM(second.r_info) * sizeof(Elf32_Sym)));
    CHECK(puts.st_shndx == SHN_UNDEF);
    CHECK(ELF32_ST_BIND(puts.st_info) == STB_GLOBAL);
}

// SPEC-MF-27, SPEC-ELF-1
TEST_CASE("elf.relocationFormat rel writes SHT_REL with each addend in its field (i386)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.EXTERN ext\nMOV R1, msg + 7\nCALL ext\n.DATA\nmsg: .ASCII \"hi\"\n",
                                 base + "/machines/I386.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream out;
    ElfWriter().write(bom, out);
    const std::string image = out.str();
    CHECK(readAt<Elf32_Ehdr>(image, 0).e_machine == 3); // EM_386
    CHECK(elf32Section(image, SHT_RELA).sh_type == SHT_NULL); // no RELA section at all
    const Elf32_Shdr rel = elf32Section(image, SHT_REL);
    CHECK(rel.sh_entsize == sizeof(Elf32_Rel));
    REQUIRE(rel.sh_size == 2 * sizeof(Elf32_Rel));
    const auto movTarget = readAt<Elf32_Rel>(image, rel.sh_offset);
    const auto callTarget = readAt<Elf32_Rel>(image, rel.sh_offset + sizeof(Elf32_Rel));
    CHECK(ELF32_R_TYPE(movTarget.r_info) == 1);  // R_386_32
    CHECK(ELF32_R_TYPE(callTarget.r_info) == 2); // R_386_PC32
    const Elf32_Shdr text = elf32Section(image, SHT_PROGBITS); // .text comes first
    CHECK(readAt<int32_t>(image, text.sh_offset + movTarget.r_offset) == 7);
    CHECK(readAt<int32_t>(image, text.sh_offset + callTarget.r_offset) == -4);
}

// SPEC-SEC-1, SPEC-SEC-4, SPEC-ELF-6
TEST_CASE("In -f elf, a .ORG section's sh_addr is its .ORG address; a named section's is 0") {
    std::string diagnosticsText;
    const Bom bom = assembleText(".ORG 0x100\nRET\n.ORG 0x2000\nRET\n.SECTION .rodata\nmsg: .ASCIZ \"hi\"\n",
                                 elf32Cpu(), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream out;
    ElfWriter().write(bom, out);
    const std::string image = out.str();
    const auto header = readAt<Elf32_Ehdr>(image, 0);
    std::vector<Elf32_Addr> addresses;
    for (size_t i = 1; i <= 3; ++i) { // the three PROGBITS sections, in section order
        addresses.push_back(readAt<Elf32_Shdr>(image, header.e_shoff + (i * sizeof(Elf32_Shdr))).sh_addr);
    }
    CHECK(addresses == std::vector<Elf32_Addr>{0x100, 0x2000, 0});
}

// SPEC-MF-27
TEST_CASE("elf.relocationFormat must be rela or rel") {
    nlohmann::json cpu = elf32Cpu();
    cpu["elf"]["relocationFormat"] = "relr";
    CHECK(loadProblems(cpu) == std::vector<std::string>{R"(elf: "relocationFormat" must be "rela" or "rel")"});
    // A label difference's pair keeps both addends in its entries (plan 0.2:E3.A12).
    cpu["elf"]["relocationFormat"] = "rel";
    constexpr int kRiscvAdd32 = 35;
    constexpr int kRiscvSub32 = 39;
    cpu["elf"]["relocations"]["add32"] = kRiscvAdd32;
    cpu["elf"]["relocations"]["sub32"] = kRiscvSub32;
    CHECK(loadProblems(cpu) == std::vector<std::string>{R"(elf: "add32" and "sub32" need "relocationFormat" "rela")"});
}

// SPEC-MF-31
TEST_CASE("elf.gotRelocations is a list of relocation types (plan 0.2:E2.A5)") {
    nlohmann::json cpu = elf32Cpu();
    constexpr int kRiscvGotHi20 = 20;
    constexpr int kX86GotPcRelX = 41;
    cpu["elf"]["gotRelocations"] = nlohmann::json::array({kRiscvGotHi20, kX86GotPcRelX});
    CHECK(loadProblems(cpu).empty());
    for (const char* bad : {R"(20)", R"([-1])", R"(["GOT_HI20"])"}) {
        cpu["elf"]["gotRelocations"] = nlohmann::json::parse(bad);
        CHECK(loadProblems(cpu) == std::vector<std::string>{R"(elf: "gotRelocations" is a list of ELF relocation types)"});
    }
}

// SPEC-MF-28
TEST_CASE("elf.globalJumps must be relocate or resolve") {
    nlohmann::json cpu = elf32Cpu();
    cpu["elf"]["globalJumps"] = "keep";
    CHECK(loadProblems(cpu) == std::vector<std::string>{R"(elf: "globalJumps" must be "relocate" or "resolve")"});
}

// SPEC-DIR-6, SPEC-ELF-5
TEST_CASE(".ALIGN is measured from the section's start and sets its ELF alignment") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nRET\n.BSS\nbuffer: .SPACE 3\n.ALIGN 8\nmore: .SPACE 8\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream image;
    ElfWriter().write(bom, image);
    const std::map<std::string, SectionHeader> sections = readSectionHeaders(image.str());
    CHECK(sections.at(".bss").size == 16); // 3, padded to 8, then 8 more
    CHECK(sections.at(".bss").addralign == 8);
    CHECK(sections.at(".text").addralign == 1);
}

// SPEC-SEC-6, SPEC-SEC-7
TEST_CASE("Absolute sections are named by what they hold; code's alignment padding is the machine file's NOPs") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const auto image = [&](const std::string& source) {
        const Bom bom = assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
        CHECK(diagnosticsText.empty());
        std::ostringstream out;
        ElfWriter().write(bom, out);
        return out.str();
    };
    // Code, data, reserved space, data again: .text, .bss, and the two data sections numbered, DATA_0 and DATA_1.
    const std::string absolute = image(".ORG 0\nRET\n.ORG 0x10\n.BYTE 1\n.ORG 0x20\n.SPACE 4\n.ORG 0x30\n.BYTE 2\n");
    const std::map<std::string, SectionHeader> sections = readSectionHeaders(absolute);
    for (const char* name : {".text", "DATA_0", ".bss", "DATA_1"}) {
        CHECK(sections.contains(name));
    }
    CHECK(!sections.contains(".data"));
    // .ALIGN 8 after a 1-byte RET: the 7-byte NOP; in data, zeros.
    const std::string named = image(".TEXT\nRET\n.ALIGN 8\nRET\n.DATA\n.BYTE 1\n.ALIGN 4\n.BYTE 2\n");
    const std::map<std::string, SectionHeader> namedSections = readSectionHeaders(named);
    const SectionHeader& text = namedSections.at(".text");
    CHECK(named.substr(text.offset, text.size) == std::string("\xC3\x0F\x1F\x80\x00\x00\x00\x00\xC3", 9));
    const SectionHeader& data = namedSections.at(".data");
    CHECK(named.substr(data.offset, data.size) == std::string("\x01\x00\x00\x00\x02", 5));
}

// SPEC-SEC-3
TEST_CASE("Reopening a section resumes it: one block, one ELF section") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\na: RET\n.DATA\nx: .LONG 1\n.TEXT\nb: RET\n", base + "/machines/AMD64.json",
                                 diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 2);
    CHECK(bom.sections[0].sectionName == ".text");
    CHECK(bom.sections[1].sectionName == ".data");
    CHECK(bom.symbols.sectionIndex().at("B") == 0);
    CHECK(bom.symbols.values().at("B") == bom.symbols.values().at("A") + 1);
    CHECK(bom.symbols.values().at("X") == 2); // .data laid out after the 2-byte .text
}

// SPEC-ELF-11
TEST_CASE("A rel field to another section gets the machine file's PC-relative relocation") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nLEA R6, [RIP + msg + 2]\n.SECTION .rodata\nmsg: .ASCII \"hi\"\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    const Relocation reloc = sectionRelocations(bom.sections.front()).front();
    CHECK(reloc.symbol == "msg");
    CHECK(reloc.type == 2);    // R_X86_64_PC32, from AMD64.json's "rel32"
    CHECK(reloc.addend == -2); // +2, based at the field's end 4 bytes on
    CHECK(reloc.offset == 3);
}

// SPEC-MF-35, SPEC-ELF-11
TEST_CASE("A relocation the machine file has no type for is reported") {
    std::string diagnosticsText;
    assembleText(".TEXT\nJE far\n.SECTION .other\nfar: RET\n", amd64ShortJeOnly(), diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText.find(R"(error: a 'pcrel8:jump' field (source line 2) needs a relocation, but "elf"."relocations" has no type for 'pcrel8:jump')") !=
          std::string::npos);
}

// SPEC-ELF-23, SPEC-DIAG-9
TEST_CASE("The PIE warning: ELF64 absolute relocations a PIE can't load, never ELF32 or other formats") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const std::string source = ".TEXT\nADD R6, msg\nMOVABS R6, msg\nLEA R6, [RIP + msg]\n.DATA\nmsg: .ADDR msg\n";
    const std::string warning = "test.asm:2: warning: 'msg' is a 32-bit absolute address; a PIE can't load it here "
                                "(link with -no-pie, or use a PC-relative form)\n"
                                "test.asm:3: warning: 'msg' is an absolute address in code ('.text'); a PIE can't load "
                                "it here (link with -no-pie, or use a PC-relative form)\n";
    // ADD's imm32 is narrower than an address, MOVABS's imm64 is address-wide but in code; LEA is PC-relative;
    // a full-width .ADDR in .data is fine.
    assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == warning);
    assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.empty());
    // ELF32: i386's MOV r32 is a full address, and no warning in any case.
    assembleText(".TEXT\nMOV R6, msg\n.DATA\nmsg: .LONG 1\n", base + "/machines/I386.json", diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText.empty());
}

// SPEC-ELF-23
TEST_CASE("The PIE warning names an .ORG block by its final name, and a data-only one isn't code") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0x1000\nMOVABS R6, msg\n.ORG 0x2000\nmsg: .QUAD msg\n", base + "/machines/AMD64.json",
                 diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:2: warning: 'msg' is an absolute address in code ('.text'); a PIE can't "
                             "load it here (link with -no-pie, or use a PC-relative form)\n");
}

// SPEC-MF-35, SPEC-MF-54, SPEC-ELF-11
TEST_CASE("AMD64's sign-extended imm32 (REX.W ADD/AND/TEST): R_X86_64_32S, and a value must fit signed") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.EXTERN msg\nADD R0, msg\nAND R0, msg\nTEST R0, msg\nADD R0, 0x7FFFFFFF\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 3);
    for (const Relocation& reloc : relocs) {
        CHECK(reloc.type == 11); // R_X86_64_32S, "addr32:signed" -- as GAS
    }
    // The CPU would read 0x80000000 as -0x80000000; GAS refuses it too.
    assembleText(".TEXT\nADD R0, 0x80000000\n", base + "/machines/AMD64.json", diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.find("2147483648 doesn't fit field 'imm32_16s' of 'ADD'") != std::string::npos);
    // No "addr32:signed" type: an error, never the zero-extending "addr32".
    std::ifstream file(base + "/machines/AMD64.json");
    nlohmann::json cpu;
    file >> cpu;
    cpu["elf"]["relocations"].erase("addr32:signed");
    assembleText(".TEXT\n.EXTERN msg\nADD R0, msg\n", cpu, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find("has no type for 'addr32:signed'") != std::string::npos);
}

// SPEC-ENC-5
TEST_CASE("AMD64 JE: the short form to a local label, the long one where the linker fills it in (as GAS)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.EXTERN ext\nJE loc\nJE ext\nJE 0x10\nloc: RET\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    const std::vector<std::uint8_t> bytes = allBytes(bom); // relocated fields are zeroed by the ELF writer, not here
    REQUIRE(bytes.size() == 15);
    CHECK(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + 4) == std::vector<std::uint8_t>{0x74, 0x0c, 0x0f, 0x84});
    CHECK(bytes[8] == 0x0f);
    CHECK(bytes[9] == 0x84);
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 2);
    CHECK(relocs[0].symbol == "ext");
    CHECK(relocs[0].type == 4); // R_X86_64_PLT32
    CHECK(relocs[1].symbol.empty());
    CHECK(relocs[1].type == 2); // R_X86_64_PC32 against no symbol
    CHECK(relocs[1].addend == 0x10 - 4);
}

// SPEC-DIR-4, SPEC-ELF-12
TEST_CASE("In -f elf, a jump to a .GLOBAL label relocates; one to a local label doesn't") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.GLOBAL gfn\nCALL lfn\nCALL gfn\nlfn: RET\ngfn: RET\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    const Relocation reloc = sectionRelocations(bom.sections.front()).front();
    CHECK(reloc.symbol == "gfn");
    CHECK(reloc.type == 4); // R_X86_64_PLT32, from AMD64.json's "pcrel32:code"
    CHECK(reloc.addend == -4);
    CHECK(reloc.offset == 6);
}

// SPEC-MF-28, SPEC-ELF-12
TEST_CASE("x86, globalJumps resolve: a jump resolves a .GLOBAL label in the same section; a call or data reference relocates (as GAS)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // as 2.46: je g -> 74 0d, no relocation; call g -> PLT32; lea g(%rip) -> PC32.
    const Bom bom = assembleText(".TEXT\n.GLOBAL g\nJE g\nCALL g\nLEA R0, [RIP + g]\ng: RET\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(bom.sections.front().lines[0].bytes == std::vector<std::uint8_t>{0x74, 0x0c}); // the short form, resolved
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 2);
    CHECK(relocs[0].type == 4); // CALL: R_X86_64_PLT32 ("pcrel32:call")
    CHECK(relocs[1].type == 2); // LEA: R_X86_64_PC32 ("pcrel32")
}

// SPEC-MF-28, SPEC-ELF-12
TEST_CASE("OR1K: a jump, branch or call to a .GLOBAL label in the same section relocates (as GAS)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // or1k-elf-as 2.46: R_OR1K_INSN_REL_26 at 0, 8 and 0x10; none for the local label.
    const Bom bom = assembleText(".TEXT\n.GLOBAL g\nl.j g\nl.nop\nl.bf g\nl.nop\nl.jal g\nl.nop\n"
                                 "l.j loc\nl.nop\ng: l.nop\nloc: l.nop\n",
                                 base + "/machines/OR1K.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 3);
    for (size_t index = 0; index < relocs.size(); ++index) {
        CHECK(relocs[index].symbol == "g");
        CHECK(relocs[index].type == 6); // R_OR1K_INSN_REL_26
        CHECK(relocs[index].offset == index * 8);
    }
}

// SPEC-ELF-12
TEST_CASE("RV32I: a jump, branch or call to a .GLOBAL label in the same section relocates (as GAS)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // riscv64-unknown-elf-as 2.46 -mno-relax: R_RISCV_JAL, R_RISCV_BRANCH, R_RISCV_JAL.
    const Bom bom = assembleText(".TEXT\n.GLOBAL g\nJ g\nBEQ R10, R11, g\nJAL R1, g\nJ loc\ng: NOP\nloc: NOP\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 3);
    CHECK(relocs[0].type == 17); // R_RISCV_JAL
    CHECK(relocs[1].type == 16); // R_RISCV_BRANCH
    CHECK(relocs[2].type == 17);
    CHECK(relocs[2].offset == 8);
}

// SPEC-ELF-15
TEST_CASE("A jump to a fixed address is a distance in bin, a symbol-less relocation in -f elf") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const std::string source = ".TEXT\nRET\nCALL 0x1000\n";
    Bom bom = assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.empty());
    CHECK(bom.sections.front().lines[1].bytes == std::vector<std::uint8_t>{0xe8, 0xfa, 0x0f, 0x00, 0x00}); // 0x1000 - 6
    bom = assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    const Relocation reloc = sectionRelocations(bom.sections.front()).front();
    CHECK(reloc.symbol.empty());
    CHECK(reloc.type == 2); // R_X86_64_PC32: with no symbol there's no PLT entry to route through
    CHECK(reloc.addend == 0x1000 - 4);
    CHECK(reloc.offset == 2);
}

// SPEC-ELF-13, SPEC-LIM-8
TEST_CASE("A relocation field that isn't byte-aligned is reported for elf only") {
    const nlohmann::json cpu = nlohmann::json::parse(R"({"cpuName":"unaligned",
        "description":{"regCount":8,"addressBits":16,"byteOrder":"little"},
        "elf":{"eMachine":62,"elfClass":64,"relocations":{"addr":10}},
        "fields":{"op":{"build":"con","value":"0b0001","bits":4,"lsb":0},
                  "addr12":{"build":"addr","bits":12,"lsb":4}},
        "instructions":{"U":{"forms":{"local|reloc":{"size":2,"fields":["op","addr12"],
                                                     "from":{"addr12":"op1.num1"}}}}}})");
    const std::string source = ".ORG 0\nhere:\n    U here\n";
    std::string diagnosticsText;
    assembleText(source, cpu, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText ==
          "test.asm:3: error: the field referring to 'here' is split or isn't byte-aligned, so -f elf can't relocate it\n");
    assembleText(source, cpu, diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.empty());
}

TEST_CASE("A fixed-address pcrel field that isn't byte-aligned is reported for elf") {
    const nlohmann::json cpu = nlohmann::json::parse(R"({"cpuName":"unaligned",
        "description":{"regCount":8,"addressBits":16,"byteOrder":"little","relOffset":"after"},
        "elf":{"eMachine":62,"elfClass":64,"relocations":{"pcrel":2}},
        "fields":{"op":{"build":"con","value":"0b0001","bits":4,"lsb":0},
                  "rel12":{"build":"pcrel","bits":12,"lsb":4}},
        "instructions":{"J":{"forms":{"imm":{"size":2,"fields":["op","rel12"],
                                             "from":{"rel12":"op1.num1"}}}}}})");
    std::string diagnosticsText;
    assembleText(".ORG 0\n    J 0x10\n", cpu, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:2: error: the field referring to a fixed address is split or isn't "
                             "byte-aligned, so -f elf can't relocate it\n");
}

// SPEC-ELF-14
TEST_CASE("machine.description.relOffset sets a pcrel relocation's addend") {
    std::string diagnosticsText;
    const std::string source = ".EXTERN far\nB far\n";
    Bom bom = assembleText(source, branchCpu("before"), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    CHECK(sectionRelocations(bom.sections.front()).front().offset == 1);
    CHECK(sectionRelocations(bom.sections.front()).front().addend == 1); // the branch is 1 byte before the field
    bom = assembleText(source, branchCpu("after"), diagnosticsText, {.format = "elf"});
    REQUIRE(sectionRelocations(bom.sections.front()).size() == 1);
    CHECK(sectionRelocations(bom.sections.front()).front().addend == -2); // the next instruction is 2 bytes past it
}

// SPEC-DIR-9, SPEC-DIR-22, SPEC-ELF-11
TEST_CASE("In -f elf, a label in a data slot gets an addr relocation of the slot's width") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".EXTERN puts\n.DATA\nt: .ADDR t + 8, puts\n.LONG t\n.WORD t\n.QUAD 5\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    // The narrower slots can't be loaded in a PIE (the ELF64 PIE warning).
    CHECK(diagnosticsText == "test.asm:4: warning: 't' is a 32-bit absolute address; a PIE can't load it here (link "
                             "with -no-pie, or use a PC-relative form)\n"
                             "test.asm:5: warning: 't' is a 16-bit absolute address; a PIE can't load it here (link "
                             "with -no-pie, or use a PC-relative form)\n");
    const std::vector<Relocation>& relocs = sectionRelocations(bom.sections.front());
    REQUIRE(relocs.size() == 4);
    CHECK(relocs[0].offset == 0);
    CHECK(relocs[0].type == 1); // R_X86_64_64, "addr64"
    CHECK(relocs[0].addend == 8);
    CHECK(relocs[1].symbol == "puts");
    CHECK(relocs[1].offset == 8);
    CHECK(relocs[2].type == 10); // R_X86_64_32, "addr32"
    CHECK(relocs[2].offset == 16);
    CHECK(relocs[3].type == 12); // R_X86_64_16, "addr16"
    CHECK(relocs[3].size == 2);
}

// SPEC-SRC-22
TEST_CASE(".SET names are not exported to the ELF symbol table") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".ORG 0\nlab: AAA\nK .SET 3\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(bom.symbols.values().size() == 1);
    CHECK(bom.symbols.values().contains("LAB"));
}

// SPEC-MF-59, SPEC-ELF-13, SPEC-LIM-8
TEST_CASE("A field with its own relocation type relocates the whole instruction, against the symbol") {
    std::string diagnosticsText;
    const Bom bom = assembleText(kAddressPartsSource, addressPartsCpu(), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<Relocation> const relocations = sectionRelocations(bom.sections.front());
    REQUIRE(relocations.size() == 3);
    // R_RISCV_HI20, LO12_I and LO12_S against msg + 4, as GNU as gives them.
    CHECK(relocations[0].type == 26);
    CHECK(relocations[1].type == 27);
    CHECK(relocations[2].type == 28);
    CHECK(relocations[2].offset == 20);
    CHECK(relocations[2].size == 4);
    CHECK(relocations[2].symbol == "msg");
    CHECK(relocations[2].addend == 4);
}

// SPEC-MF-59, SPEC-ELF-13
TEST_CASE("RELA clears just a whole-instruction relocation's field; REL can't hold one") {
    std::string diagnosticsText;
    const Bom bom = assembleText(kAddressPartsSource, addressPartsCpu(), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream out;
    ElfWriter().write(bom, out);
    const std::string image = out.str();
    const Elf32_Shdr text = elf32Section(image, SHT_PROGBITS);
    CHECK(image.substr(text.sh_offset + 12, 12) ==
          std::string("\x37\x05\x00\x00\x13\x05\x05\x00\x23\x20\xb5\x00", 12));

    nlohmann::json rel = addressPartsCpu();
    rel["elf"]["relocationFormat"] = "rel";
    assembleText(kAddressPartsSource, rel, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find(R"(needs "relocationFormat" "rela")") != std::string::npos);
}

namespace {
constexpr unsigned kByteBits = 8;

// A big-endian ELF32 field.
uint32_t bigEndian32(const std::string& image, size_t offset) {
    uint32_t value = 0;
    for (size_t byte = 0; byte < 4; ++byte) {
        value = (value << kByteBits) | static_cast<unsigned char>(image.at(offset + byte));
    }
    return value;
}
uint32_t bigEndian16(const std::string& image, size_t offset) {
    return (static_cast<uint32_t>(static_cast<unsigned char>(image.at(offset))) << kByteBits) |
           static_cast<unsigned char>(image.at(offset + 1));
}
// The file offset of a big-endian ELF32 image's first section of `type`; 0 if none.
uint32_t bigEndianSectionOffset(const std::string& image, uint32_t type) {
    uint32_t const headers = bigEndian32(image, offsetof(Elf32_Ehdr, e_shoff));
    uint32_t const count = bigEndian16(image, offsetof(Elf32_Ehdr, e_shnum));
    for (uint32_t index = 0; index < count; ++index) {
        size_t const header = headers + (index * sizeof(Elf32_Shdr));
        if (bigEndian32(image, header + offsetof(Elf32_Shdr, sh_type)) == type) {
            return bigEndian32(image, header + offsetof(Elf32_Shdr, sh_offset));
        }
    }
    return 0;
}
} // namespace

// SPEC-MF-23, SPEC-ELF-1
TEST_CASE("A big-endian CPU's ELF is ELFDATA2MSB, every header, symbol and relocation field most significant byte first") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.EXTERN x\nl.movhi r3, ha(x + 0x12345)\n", base + "/machines/OR1K.json",
                                 diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream out;
    ElfWriter().write(bom, out);
    const std::string image = out.str();
    CHECK(image[EI_DATA] == ELFDATA2MSB);
    CHECK(bigEndian16(image, offsetof(Elf32_Ehdr, e_type)) == ET_REL);
    CHECK(bigEndian16(image, offsetof(Elf32_Ehdr, e_machine)) == 92); // EM_OPENRISC
    uint32_t const text = bigEndianSectionOffset(image, SHT_PROGBITS);
    uint32_t const rela = bigEndianSectionOffset(image, SHT_RELA);
    REQUIRE(text != 0);
    REQUIRE(rela != 0);
    CHECK(image.substr(text, 4) == std::string("\x18\x60\x00\x00", 4)); // l.movhi r3, with ha() cleared
    CHECK(bigEndian32(image, rela + offsetof(Elf32_Rela, r_offset)) == 0);
    CHECK((bigEndian32(image, rela + offsetof(Elf32_Rela, r_info)) & 0xffU) == 35); // R_OR1K_AHI16
    CHECK(bigEndian32(image, rela + offsetof(Elf32_Rela, r_addend)) == 0x12345);
}

// SPEC-ELF-24
TEST_CASE("-g: the DWARF sections and their relocations, only when asked for") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string source = base + "/examples/AMD64.asm";
    const std::string cpu = base + "/machines/AMD64.json";
    const DebugSource debug{.name = "AMD64.asm", .directory = "/work", .producer = "ptasm test"};
    const std::map<std::string, SectionHeader> with = readSectionHeaders(runWriter(source, cpu, ElfWriter(debug)));
    for (const char* name : {".debug_abbrev", ".debug_info", ".debug_line", ".debug_aranges", ".rela.debug_info",
                             ".rela.debug_line", ".rela.debug_aranges"}) {
        CAPTURE(name);
        REQUIRE(with.contains(name));
    }
    CHECK(with.at(".debug_line").type == SHT_PROGBITS);
    CHECK(with.at(".debug_line").flags == 0); // not loaded
    CHECK(!with.contains(".debug_rnglists")); // one code section: low_pc and high_pc
}

TEST_CASE("Without -g, no DWARF sections") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::map<std::string, SectionHeader> without =
        readSectionHeaders(runWriter(base + "/examples/AMD64.asm", base + "/machines/AMD64.json", ElfWriter()));
    CHECK(!without.contains(".debug_info"));
    CHECK(!without.contains(".debug_line"));
}

// SPEC-ELF-26
TEST_CASE("-g with no instructions in a code section: no debug sections") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".DATA\nvalue: .LONG 7\n", base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::ostringstream image;
    ElfWriter(DebugSource{.name = "data.asm", .directory = "/work", .producer = "ptasm test"}).write(bom, image);
    const std::map<std::string, SectionHeader> sections = readSectionHeaders(image.str());
    CHECK(sections.contains(".data"));
    CHECK(!sections.contains(".debug_info"));
    CHECK(!sections.contains(".debug_line"));
}

// SPEC-ELF-25
TEST_CASE("-g needs an absolute relocation type for 32-bit offsets and for addresses") {
    const std::string base = PTASM_SOURCE_DIR;
    nlohmann::json machine = readJson(base + "/machines/MSP430.json");
    machine["elf"]["relocations"].erase("addr32");
    std::string diagnosticsText;
    const Bom bom = assembleText(readFile(base + "/examples/MSP430.asm"), machine, diagnosticsText);
    REQUIRE(diagnosticsText.empty());
    std::ostringstream text;
    Diagnostics diagnostics(text);
    ElfWriter(DebugSource{.name = "MSP430.asm"}).check(bom, diagnostics);
    diagnostics.flush();
    CHECK(text.str().find("-g needs \"elf\".\"relocations\" to give 'addr32'") != std::string::npos);
    std::ostringstream quiet;
    Diagnostics noDebug(quiet);
    ElfWriter().check(bom, noDebug);
    noDebug.flush();
    CHECK(quiet.str().find("-g needs") == std::string::npos);
}

// SPEC-ELF-25
TEST_CASE("dwarfAddressSize: the address bits rounded up to 2, 4 or 8 bytes") {
    CHECK(dwarfAddressSize(16) == 2);
    CHECK(dwarfAddressSize(24) == 4);
    CHECK(dwarfAddressSize(32) == 4);
    CHECK(dwarfAddressSize(64) == 8);
}

// SPEC-SRC-16, SPEC-EXPR-11, SPEC-MF-60, SPEC-SEM-27, SPEC-ELF-9, SPEC-ELF-21
TEST_CASE("RV32I's %pcrel_hi/%pcrel_lo pairs and numbered labels (plan 0.2:E3.T1): llvm-mc's bytes") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".text\n"
                                 "f:  lla a0, msg\n"
                                 "    la a1, ext\n"
                                 "1:  auipc a2, %pcrel_hi(msg+4)\n"
                                 "    lw a3, %pcrel_lo(1b)(a2)\n"
                                 "    sw a3, %pcrel_lo(1b)(a2)\n"
                                 "    lla a4, 2f\n"
                                 "2:  j 1b\n"
                                 "    lw a5, msg\n"
                                 "    sw a5, msg, t1\n"
                                 ".data\n"
                                 "    .word 0\n"
                                 "msg: .word 1, 2\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<std::uint8_t> text;
    for (const Statement& line : bom.sections.front().lines) {
        text.insert(text.end(), line.bytes.begin(), line.bytes.end());
    }
    // llvm-mc -triple=riscv32 -mattr=-relax: lla to 2f, in this section, is resolved (addi a4, a4, 8).
    CHECK(text == std::vector<std::uint8_t>{0x17, 0x05, 0x00, 0x00, 0x13, 0x05, 0x05, 0x00, 0x97, 0x05, 0x00, 0x00,
                                            0x93, 0x85, 0x05, 0x00, 0x17, 0x06, 0x00, 0x00, 0x83, 0x26, 0x06, 0x00,
                                            0x23, 0x20, 0xd6, 0x00, 0x17, 0x07, 0x00, 0x00, 0x13, 0x07, 0x87, 0x00,
                                            0x6f, 0xf0, 0xdf, 0xfe, 0x97, 0x07, 0x00, 0x00, 0x83, 0xa7, 0x07, 0x00,
                                            0x17, 0x03, 0x00, 0x00, 0x23, 0x20, 0xf3, 0x00});
    std::vector<Relocation> const relocations = sectionRelocations(bom.sections.front());
    REQUIRE(relocations.size() == 11);
    std::vector<std::pair<size_t, int>> placed;
    for (const Relocation& reloc : relocations) {
        placed.emplace_back(reloc.offset, reloc.type.value_or(-1));
        // Each %pcrel_lo names its %pcrel_hi's label itself, at its own address.
        CHECK(reloc.namesSymbol == (reloc.type == 24 || reloc.type == 25));
    }
    // R_RISCV_PCREL_HI20 (23), PCREL_LO12_I (24), PCREL_LO12_S (25).
    CHECK(placed == std::vector<std::pair<size_t, int>>{{0, 23}, {4, 24}, {8, 23}, {12, 24}, {16, 23}, {20, 24},
                                                        {24, 25}, {40, 23}, {44, 24}, {48, 23}, {52, 25}});
    CHECK(relocations[0].symbol == "msg");
    CHECK(relocations[2].symbol == "ext");
    CHECK(relocations[4].addend == 4);
    CHECK(relocations[5].symbol == relocations[6].symbol);
    CHECK(bom.symbols.values().at(bom.symbols.key(relocations[5].symbol)) == 16);
    // In .symtab as llvm-mc names its own labels; no name ptasm made up internally.
    std::ostringstream object;
    ElfWriter().write(bom, object);
    CHECK(object.str().find(std::string(".Ltmp4\0", 7)) != std::string::npos);
    CHECK(object.str().find(".Lstep@") == std::string::npos);
    CHECK(object.str().find(".L1@") == std::string::npos);
}

// SPEC-EXPR-12, SPEC-MF-31, SPEC-ELF-20
TEST_CASE("GOT access (plan 0.2:E2.A5): the linker's, against the symbol itself, as GNU as and llvm-mc write it") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const relocationsOf = [&](const std::string& source, const std::string& machine,
                                   Syntax syntax = Syntax::intel) {
        Bom const bom = assembleText(source, base + "/machines/" + machine, diagnosticsText,
                                     {.syntax = syntax, .format = "elf"});
        CHECK(diagnosticsText.empty());
        return sectionRelocations(bom.sections.front());
    };
    // RISC-V's %got_pcrel_hi, even to a label in its own section, and the %pcrel_lo paired with it.
    std::vector<Relocation> relocations =
        relocationsOf(".text\nhere:\n1: auipc a0, %got_pcrel_hi(here)\nlw a0, %pcrel_lo(1b)(a0)\n", "RV32I.json");
    REQUIRE(relocations.size() == 2);
    CHECK(relocations[0].type == 20); // R_RISCV_GOT_HI20
    CHECK(relocations[0].symbol == "here");
    CHECK(relocations[0].namesSymbol);
    CHECK(relocations[1].type == 24);
    CHECK(relocations[1].namesSymbol);
    // OR1K's parts, by their own types, and GCC's l.jal 8: a distance, not an address.
    relocations = relocationsOf(".text\nl.jal 8\nl.movhi r17, gotpchi(_GLOBAL_OFFSET_TABLE_-4)\n"
                                "l.ori r17, r17, gotpclo(_GLOBAL_OFFSET_TABLE_+0)\nl.lwz r3, got(x)(r17)\n"
                                "l.movhi r3, gotoffha(x)\nl.sw gotofflo(x)(r3), r4\nl.jal plt(x)\n",
                                "OR1K.json");
    std::vector<std::pair<size_t, int>> placed;
    for (const Relocation& reloc : relocations) {
        placed.emplace_back(reloc.offset, reloc.type.value_or(-1));
        CHECK_FALSE(reloc.namesSymbol); // OR1K's GNU as relocates a local one against its section
    }
    CHECK(placed == std::vector<std::pair<size_t, int>>{{4, 12}, {8, 13}, {12, 14}, {16, 36}, {20, 40}, {24, 15}});
    CHECK(relocations[0].addend == -4);
    // AMD64: a local label through the GOT is named, and call *x@GOTPCREL(%rip) is GOTPCRELX.
    relocations = relocationsOf(".text\n.Lx: movq .Lx@GOTPCREL(%rip), %rax\ncallq *f@GOTPCREL(%rip)\n", "AMD64.json",
                                Syntax::att);
    REQUIRE(relocations.size() == 2);
    CHECK(relocations[0].type == 42);
    CHECK(relocations[0].namesSymbol);
    CHECK(relocations[1].type == 41);
    CHECK(relocations[1].offset == 9);
    CHECK(relocations[1].fieldMask.empty());
}

// SPEC-DIR-33, SPEC-DIR-34, SPEC-MF-70, SPEC-SEM-20, SPEC-SEM-21, SPEC-SEM-25
TEST_CASE("isPic() (plan 0.2:E2.A5): .option pic and --pic make RISC-V's la the GOT's, as GNU as and llvm-mc") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const typesOf = [&](const std::string& source, bool pic) {
        Bom const bom = assembleText(".text\n" + source, base + "/machines/RV32I.json", diagnosticsText,
                                     {.format = "elf", .pic = pic});
        CHECK(diagnosticsText.empty());
        std::vector<int> types;
        for (const Relocation& reloc : sectionRelocations(bom.sections.front())) {
            types.push_back(reloc.type.value_or(-1));
        }
        return types;
    };
    // R_RISCV_GOT_HI20 (20) + PCREL_LO12_I (24) under PIC; PCREL_HI20 (23) + 24 without; lla never changes.
    CHECK(typesOf("la a0, x\n", false) == std::vector<int>{23, 24});
    CHECK(typesOf("la a0, x\n", true) == std::vector<int>{20, 24});
    CHECK(typesOf(".option pic\nla a0, x\nlla a1, x\n.option nopic\nla a2, x\n", false) ==
          std::vector<int>{20, 24, 23, 24, 23, 24});
    CHECK(typesOf(".option nopic\nla a0, x\n", true) == std::vector<int>{23, 24});
    // A constant known in pass 1 is still li's instructions, as llvm-mc writes it.
    CHECK(typesOf(".option pic\nla a0, 12\n", false).empty());
    // call f@plt is call f: R_RISCV_CALL_PLT (19), as both read it.
    CHECK(typesOf("call f@plt\ntail f@plt\n", false) == std::vector<int>{19, 19});
    // .option norelax is accepted: ptasm asks for no relaxation anyway.
    assembleText(".text\n.option norelax\n", base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    // Another .option is still an error.
    assembleText(".text\n.option rvc\n", base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:2: error: .option rvc needs the compressed forms: assemble with --model c\n");
    diagnosticsText.clear();
    assembleText(".text\n.option relax\n", base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText ==
          "test.asm:2: error: .option is read as .option pic, nopic, rvc, norvc, norelax, push or pop only\n");
}

// SPEC-DIR-47
TEST_CASE(".option push and .option pop (plan 0.3:E7.A2): pic's state saved and restored, as GNU as and llvm-mc") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const typesOf = [&](const std::string& source, bool pic) {
        Bom const bom = assembleText(".text\n" + source, base + "/machines/RV32I.json", diagnosticsText,
                                     {.format = "elf", .pic = pic});
        CHECK(diagnosticsText.empty());
        std::vector<int> types;
        for (const Relocation& reloc : sectionRelocations(bom.sections.front())) {
            types.push_back(reloc.type.value_or(-1));
        }
        return types;
    };
    // GOT_HI20 (20) inside the block, PCREL_HI20 (23) after it, as both references write it.
    CHECK(typesOf(".option nopic\n.option push\n.option pic\nla a0, x\n.option pop\nla a1, x\n", false) ==
          std::vector<int>{20, 24, 23, 24});
    // --pic is the state pushed when the source hasn't set one.
    CHECK(typesOf(".option push\n.option nopic\nla a0, x\n.option pop\nla a1, x\n", true) ==
          std::vector<int>{23, 24, 20, 24});
    // Nested, and an unpopped push at the end is no error.
    CHECK(typesOf(".option push\n.option pic\n.option push\n.option nopic\n.option pop\nla a0, x\n.option push\n",
                  false) == std::vector<int>{20, 24});
    // A pop with nothing pushed is an error, in both references' words.
    assembleText(".text\n.option push\n.option pop\n.option pop\n", base + "/machines/RV32I.json", diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:4: error: .option pop with no .option push\n");
}

// SPEC-SRC-16, SPEC-EXPR-11, SPEC-ELF-21
TEST_CASE("Numbered labels and %pcrel_lo: what isn't one") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const errorsOf = [&](const std::string& source) {
        assembleText(".text\n" + source, base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
        return diagnosticsText;
    };
    CHECK(errorsOf("j 1b\n") == "test.asm:2: error: '1b': no label 1 before it\n");
    CHECK(errorsOf("j 3f\n") == "test.asm:2: error: '3f': no label 3 after it\n");
    std::string const unpaired =
        "error: %pcrel_lo(...) must name the label of an instruction in its section that takes %pcrel_hi(...) or "
        "%got_pcrel_hi(...)\n";
    CHECK(errorsOf("1: nop\naddi a0, a0, %pcrel_lo(1b)\n") == "test.asm:3: " + unpaired);
    CHECK(errorsOf("addi a0, a0, %pcrel_lo(1f)\n1: nop\n") == "test.asm:2: " + unpaired);
    // Before its %pcrel_hi, as GNU as and llvm-mc take it: against the label, as llvm-mc writes it.
    Bom const before = assembleText(".text\naddi a0, a0, %pcrel_lo(1f)\n1: auipc a0, %pcrel_hi(y)\n",
                                    base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<Relocation> const relocations = sectionRelocations(before.sections.front());
    REQUIRE(relocations.size() == 2);
    CHECK(relocations[0].type == 24);
    CHECK(relocations[0].namesSymbol);
    CHECK(relocations[1].type == 23);
    CHECK(relocations[1].symbol == "y");
    // A numbered label may be defined again, and 07 is 7.
    CHECK(errorsOf("07: nop\n7: j 7b\nj 7f\n7: nop\n").empty());
}

// SPEC-SEM-20, SPEC-SEM-21
TEST_CASE("RV32I's lla of a constant (plan 0.2:E3.A13): li's instructions, as GNU as and llvm-mc write them") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".text\n.equ abs, 0x1234\nlla a0, 5\nlla a1, 0x1000\nlla a2, abs\nla a3, -3\n"
                                 "lla a5, later\n.equ later, 0x800\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    // A constant defined later is the auipc pair, as both write it.
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x13, 0x05, 0x50, 0x00, 0xb7, 0x15, 0x00, 0x00, 0x37, 0x16,
                                                     0x00, 0x00, 0x13, 0x06, 0x46, 0x23, 0x93, 0x06, 0xd0, 0xff,
                                                     0x97, 0x07, 0x00, 0x00, 0x93, 0x87, 0x07, 0x00});
}

// SPEC-LIM-4
TEST_CASE("RV32I: TLS models other than local-exec are refused, never written wrongly") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".text\nauipc a0, %tls_ie_pcrel_hi(x)\nla.tls.gd a1, x\n", base + "/machines/RV32I.json", diagnosticsText,
                 {.format = "elf"});
    CHECK(diagnosticsText.find("test.asm:2: error: AUIPC has no 'reg, %tls_ie_pcrel_hi(") != std::string::npos);
    CHECK(diagnosticsText.find("test.asm:3: error: 'LA.TLS.GD' isn't an instruction of RV32I") != std::string::npos);
}

// SPEC-DIR-25, SPEC-MF-57, SPEC-ELF-7, SPEC-ELF-19
TEST_CASE("RV32I's TLS markers (plan 0.2:E3.A11): %tprel_add relocates and fills no bits, against the symbol") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".text\nlui a5, %tprel_hi(x)\nadd a5, a5, tp, %tprel_add(x)\nlw a0, %tprel_lo(x)(a5)\n"
                                 ".section .tbss, \"awT\", @nobits\nx: .zero 4\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<Relocation> const relocations = sectionRelocations(bom.sections.front());
    REQUIRE(relocations.size() == 3);
    // R_RISCV_TPREL_HI20, TPREL_ADD, TPREL_LO12_I, as GNU as writes them; the add is add a5, a5, tp.
    CHECK(relocations[0].type == 29);
    CHECK(relocations[1].type == 32);
    CHECK(relocations[1].offset == 4);
    CHECK(relocations[2].type == 30);
    CHECK(std::vector<std::uint8_t>(bom.sections.front().lines[1].bytes.begin(),
                                    bom.sections.front().lines[1].bytes.end()) ==
          std::vector<std::uint8_t>{0xb3, 0x87, 0x47, 0x00});
    CHECK(relocations[1].symbol == "x");
    // That a local thread-local variable keeps its own symbol, STT_TLS, in .symtab is
    // gcc-tls-rv32i's (GCC's static __thread buffer, against GNU as's object).
}

// SPEC-DIR-31, SPEC-MF-32
TEST_CASE("e_flags from the machine file's elf.flags (plan 0.2:E4.A11): OR1K's .nodelay, as GNU as writes it") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    constexpr size_t kFlagsOffset = 0x24; // Elf32_Ehdr's e_flags
    auto const flagsOf = [&](const std::string& source, const nlohmann::json& cpu) {
        Bom const bom = assembleText(source, cpu, diagnosticsText, {.format = "elf"});
        std::ostringstream object;
        ElfWriter().write(bom, object);
        return bigEndian32(object.str(), kFlagsOffset);
    };
    nlohmann::json or1k = readJson(base + "/machines/OR1K.json");
    // or1k-elf-as 2.46: EF_OR1K_NODELAY (1) wherever .nodelay is, written once or twice; else 0.
    CHECK(flagsOf(".text\nl.nop\n", or1k) == 0);
    CHECK(flagsOf(".text\nl.nop\n.nodelay\n.NODELAY\n", or1k) == 1);
    CHECK(diagnosticsText.empty());
    assembleText(".text\n.nodelay 1\n", or1k, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:2: error: .nodelay takes nothing: it sets the ELF header's EF_OR1K_NODELAY\n");
    // A flag with no directive is always set, ORed with the source's.
    or1k["elf"]["flags"]["EF_TEST"] = {{"value", 4}};
    CHECK(flagsOf(".text\nl.nop\n.nodelay\n", or1k) == 5);
    // A malformed entry is the machine file's problem.
    or1k["elf"]["flags"]["EF_BAD"] = {{"value", -1}};
    std::vector<std::string> const problems = loadProblems(or1k);
    CHECK(std::ranges::any_of(problems, [](const std::string& problem) {
        return problem.find(R"(elf.flags: 'EF_BAD' is {"value": a number >= 0)") != std::string::npos;
    }));
}

// SPEC-MF-30, SPEC-ELF-2
TEST_CASE("An empty source writes a valid empty object (plan 0.2:E4.A13), as GNU as and llvm-mc do") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const image = [&](const std::string& source, const nlohmann::json& cpu) {
        Bom const bom = assembleText(source, cpu, diagnosticsText, {.format = "elf"});
        std::ostringstream object;
        ElfWriter().write(bom, object);
        return object.str();
    };
    // Each section's name and type, in order (an ELF32 little-endian image).
    auto const sections = [](const std::string& object) {
        std::vector<std::pair<std::string, Elf32_Word>> found;
        const auto header = readAt<Elf32_Ehdr>(object, 0);
        const auto names = readAt<Elf32_Shdr>(object, header.e_shoff + (header.e_shstrndx * sizeof(Elf32_Shdr)));
        for (size_t i = 1; i < header.e_shnum; ++i) {
            const auto section = readAt<Elf32_Shdr>(object, header.e_shoff + (i * sizeof(Elf32_Shdr)));
            size_t const start = names.sh_offset + section.sh_name;
            found.emplace_back(object.substr(start, object.find('\0', start) - start), section.sh_type);
        }
        return found;
    };
    using Sections = std::vector<std::pair<std::string, Elf32_Word>>;
    // llvm-mc (no elf.defaultSections): an empty .text and the symbol table.
    for (const char* source : {"", ".text\n"}) {
        std::string const object = image(source, elf32Cpu());
        bool const whole = object.size() >= sizeof(Elf32_Ehdr);
        CHECK(whole);
        if (!whole) {
            continue;
        }
        CHECK(object.substr(0, 4) == "\x7f" "ELF");
        Sections const got = sections(object);
        CHECK(std::ranges::count(got, std::pair<std::string, Elf32_Word>{".text", SHT_PROGBITS}) == 1);
        CHECK(std::ranges::count(got, std::pair<std::string, Elf32_Word>{".symtab", SHT_SYMTAB}) == 1);
        CHECK(elf32Section(object, SHT_PROGBITS).sh_size == 0);
    }
    // GNU as (RV32I's elf.defaultSections): .text, .data and .bss.
    for (const char* source : {"", ".text\n"}) {
        Sections const got = sections(image(source, readJson(base + "/machines/RV32I.json")));
        for (const auto& wanted : Sections{{".text", SHT_PROGBITS}, {".data", SHT_PROGBITS}, {".bss", SHT_NOBITS},
                                           {".symtab", SHT_SYMTAB}}) {
            CHECK(std::ranges::count(got, wanted) == 1);
        }
    }
    CHECK(diagnosticsText.empty());
    // OR1K's .nodelay alone still sets e_flags, as GNU as writes it.
    constexpr size_t kFlagsOffset = 0x24;
    std::string const nodelay = image(".nodelay\n", readJson(base + "/machines/OR1K.json"));
    bool const whole = nodelay.size() >= sizeof(Elf32_Ehdr);
    CHECK(whole);
    CHECK((whole && bigEndian32(nodelay, kFlagsOffset) == 1));
}

// SPEC-MF-35, SPEC-ELF-17, SPEC-LIM-1
TEST_CASE("RV32I's label differences in data (plan 0.2:E3.A12): ADD/SUB pairs, as GNU as and llvm-mc write them") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // .L3 the table's own label, f in .text, ext undefined; g - f cancels (llvm-mc's way).
    const Bom bom = assembleText(".text\nf: nop\ng: nop\n.section .rodata\n.L3:\n"
                                 ".word f - .L3\n.half f - .L3\n.byte f - .L3\n.dword f - .L3\n.word f - .L3 + 8\n"
                                 ".word ext - .L3\n.word .L3 - ext\n.word g - f\n.dword f\n.dword 0x123456789\n",
                                 base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<Relocation> const relocations = sectionRelocations(bom.sections.back());
    // offset, type (R_RISCV_ADD8..64 33-36, SUB8..64 37-40, R_RISCV_64 2), symbol, addend.
    std::vector<std::tuple<size_t, int, std::string, int64_t>> placed;
    placed.reserve(relocations.size());
    for (const Relocation& reloc : relocations) {
        placed.emplace_back(reloc.offset, reloc.type.value_or(-1), reloc.symbol, reloc.addend);
    }
    CHECK(placed == std::vector<std::tuple<size_t, int, std::string, int64_t>>{
                        {0, 35, "f", 0},    {0, 39, ".L3", 0},  {4, 34, "f", 0},     {4, 38, ".L3", 0},
                        {6, 33, "f", 0},    {6, 37, ".L3", 0},  {7, 36, "f", 0},     {7, 40, ".L3", 0},
                        {15, 35, "f", 8},   {15, 39, ".L3", 0}, {19, 35, "ext", 0},  {19, 39, ".L3", 0},
                        {23, 35, ".L3", 0}, {23, 39, "ext", 0}, {31, 2, "f", 0}});
    std::vector<std::uint8_t> rodata;
    for (const Statement& line : bom.sections.back().lines) {
        rodata.insert(rodata.end(), line.bytes.begin(), line.bytes.end());
    }
    REQUIRE(rodata.size() == 47);
    CHECK(std::vector<std::uint8_t>(rodata.begin() + 27, rodata.begin() + 31) == std::vector<std::uint8_t>{4, 0, 0, 0});
    CHECK(std::vector<std::uint8_t>(rodata.begin() + 39, rodata.end()) ==
          std::vector<std::uint8_t>{0x89, 0x67, 0x45, 0x23, 0x01, 0x00, 0x00, 0x00});
}

// SPEC-DIR-16, SPEC-MF-80
TEST_CASE(".dword only where the machine file gives its width (plan 0.2:E3.A12): RISC-V's, not x86's") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // x86's GNU as ("unknown pseudo-op") and llvm-mc ("unknown directive") reject it.
    assembleText(".text\n.dword 1\n", base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText == "test.asm:2: error: unknown directive '.dword'\n");
    nlohmann::json rv32i = readJson(base + "/machines/RV32I.json");
    constexpr int kNoSuchWidth = 48;
    rv32i["syntaxes"]["gas"]["dword"] = kNoSuchWidth;
    std::vector<std::string> const problems = loadProblems(rv32i);
    CHECK(std::ranges::any_of(problems, [](const std::string& problem) {
        return problem == R"(syntaxes.gas: "dword" is .dword's width in bits: 16, 32 or 64)";
    }));
}

// SPEC-DIAG-9
TEST_CASE("-f elf for a machine with no eMachine warns: EM_NONE objects are refused by standard linkers") {
    Machine machine;
    machine.elf = Elf{};
    std::ostringstream none;
    Diagnostics noneDiagnostics(none);
    ElfWriter().checkMachine(machine, noneDiagnostics);
    noneDiagnostics.flush();
    CHECK(noneDiagnostics.errorCount() == 0);
    CHECK(noneDiagnostics.warningCount() == 1);
    CHECK(none.str().find("EM_NONE") != std::string::npos);

    constexpr int kAmd64 = 62;
    machine.elf->eMachine = kAmd64;
    std::ostringstream named;
    Diagnostics namedDiagnostics(named);
    ElfWriter().checkMachine(machine, namedDiagnostics);
    namedDiagnostics.flush();
    CHECK(namedDiagnostics.warningCount() == 0);
}
