#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cstddef>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/SystemFile.h"

#include "DecodeTree.h"
#include "Emulator.h"
#include "Problem.h"
#include "QemuTarget.h"

namespace {

size_t count(const std::string& text, const std::string& part) {
    size_t found = 0;
    for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) {
        ++found;
    }
    return found;
}

LoadedCpu loadRv32i(const std::string& path, const std::optional<std::string>& model) {
    std::ostringstream text;
    Diagnostics diagnostics(text);
    std::optional<LoadedCpu> cpu = loadCpuFile(path, diagnostics, model);
    if (!cpu) {
        throw std::logic_error("RV32I didn't load: " + text.str());
    }
    return std::move(*cpu);
}

// RV32I as ptsim has it, and one of its instructions by its pattern name.
class Rv32i {
public:
    explicit Rv32i(const std::optional<std::string>& model = std::nullopt)
        : cpu(loadRv32i(path(), model)), qemu(makeTarget()) {}
    Rv32i(const Rv32i&) = delete;
    Rv32i& operator=(const Rv32i&) = delete;
    Rv32i(Rv32i&&) = delete;
    Rv32i& operator=(Rv32i&&) = delete;
    ~Rv32i() = default;

    [[nodiscard]] const ptsim::QemuTarget& target() const { return qemu; }

    [[nodiscard]] const ptsim::DecodedInstruction& instruction(const std::string& pattern) const {
        for (const ptsim::DecodedInstruction& decoded : qemu.instructions) {
            if (decoded.pattern == pattern) {
                return decoded;
            }
        }
        throw std::logic_error("no instruction " + pattern);
    }

private:
    static std::string path() { return std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json"; }

    ptsim::QemuTarget makeTarget() {
        std::ostringstream text;
        Diagnostics diagnostics(text);
        std::optional<ptasm::System> const system = ptasm::loadSystemFile(path(), cpu, diagnostics);
        ptsim::Problems problems;
        return ptsim::qemuTarget(cpu, system, "riscv32a", "RV32I.json", problems);
    }

    LoadedCpu cpu;
    ptsim::QemuTarget qemu;
};

} // namespace

TEST_CASE("a body written with tlib's names") {
    Rv32i const rv32i;
    ptsim::Problems problems;
    // csrrc: constants, helper calls through the CPU state, and temporaries made under a condition.
    const ptsim::DecodedInstruction& csrrc = rv32i.instruction("csrrc");

    std::string const qemu = ptsim::translateInstruction(rv32i.target(), csrrc, problems, ptsim::qemuNames());
    std::string const tlib = ptsim::translateInstruction(rv32i.target(), csrrc, problems, ptsim::tlibNames());
    REQUIRE(problems.empty());

    SUBCASE("QEMU's names, and nothing freed") {
        CHECK(count(qemu, "tcg_constant_i32(") > 0);
        CHECK(count(qemu, "tcg_env") > 0);
        CHECK(count(qemu, "tcg_temp_free_i32") == 0);
    }
    SUBCASE("tlib's constant and env") {
        CHECK(count(tlib, "tcg_const_local_i32(") > 0);
        CHECK(count(tlib, "tcg_constant_i32") == 0);
        CHECK(count(tlib, "cpu_env") > 0);
        CHECK(count(tlib, "tcg_env") == 0);
    }
    SUBCASE("tlib's temporaries live across a branch") {
        // tlib's plain temporaries die at a basic block's end; the bodies branch (a skipped write)
        CHECK(count(tlib, "tcg_temp_new_i32") == 0);
        CHECK(count(tlib, "tcg_const_i32(") == 0);
        CHECK(count(tlib, "tcg_temp_local_new_i32") > 0);
    }
    SUBCASE("tlib frees each temporary once") {
        size_t const made = count(tlib, "tcg_temp_local_new_i32") + count(tlib, "tcg_const_local_i32(");
        REQUIRE(made > 0);
        CHECK(count(tlib, "tcg_temp_free_i32") == made);
        CHECK(count(tlib, "tcg_const_local_i32(") == count(tlib, " = tcg_const_local_i32(")); // never inline in an expression
        for (size_t number = 0; number < made; ++number) {
            CHECK(count(tlib, "tcg_temp_free_i32(t" + std::to_string(number) + ");") == 1);
        }
    }
}

TEST_CASE("MULHSU with tlib's operations") {
    // tlib has mulu2 and muls2, not QEMU's mulsu2 (plan 0.3:E19.T87)
    Rv32i const rv32i("virt");
    ptsim::Problems problems;
    std::string const tlib =
        ptsim::translateInstruction(rv32i.target(), rv32i.instruction("mulhsu"), problems, ptsim::tlibNames());
    REQUIRE(problems.empty());
    CHECK(count(tlib, "tcg_gen_mulsu2_i32") == 0);
    CHECK(count(tlib, "tcg_gen_mulu2_i32") == 1);
}

TEST_CASE("a system file's \"models\": the applied model's reset and memory (SPEC-SYS-7)") {
    std::string const path = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::ifstream file(ptasm::systemPathFor(path));
    nlohmann::json json = nlohmann::json::parse(file, nullptr, true, true);
    json["models"]["ibex"]["memory"] = {{"misaligned", {{"trap", "load_misaligned"}}}};
    auto const load = [&](const std::optional<std::string>& model) {
        LoadedCpu const cpu = loadRv32i(path, model);
        Problems found;
        ptasm::System const system = ptasm::loadSystem(json, cpu, "RV32I", found);
        REQUIRE(found.empty());
        return system;
    };

    ptasm::System const ibex = load("ibex");
    CHECK(ibex.registers.at("misa").reset == 0x40101104);
    CHECK(ibex.registers.at("mstatus").reset == 0x80);
    CHECK(ibex.registers.at("mtvec").reset == 0x1);
    CHECK(ibex.registers.at("marchid").reset == 0x16);
    CHECK(ibex.registers.at("tdata1").reset == 0x28001000);
    CHECK(ibex.registers.at("dcsr").reset == 0x40000003);
    CHECK(ibex.registers.at("priv").reset == 3); // the file's own, not the model's to change
    CHECK(ibex.misaligned.load == "load_misaligned");

    CHECK(load("virt").registers.at("misa").reset == 0x40141104);

    ptasm::System const other = load("bare-metal"); // no entry of its own
    CHECK(other.registers.at("misa").reset == 0x40000100);
    CHECK(other.misaligned.load == "allow");
}

TEST_CASE("the per-emulator names") {
    CHECK(ptsim::tlibNames().env == "cpu_env");
    CHECK(ptsim::tlibNames().constant("0") == "tcg_const_local_i32(0)");
    CHECK(ptsim::qemuNames().env == "tcg_env");
    CHECK(ptsim::qemuNames().release("t0").empty());
}
