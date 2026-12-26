#include "Emulator.h"

#include <string>
#include <string_view>

namespace ptsim {
namespace {

constexpr int kHalfWord = 16;
constexpr std::string_view kOrder = "{order}";

} // namespace

std::string Emulator::fetch(int bits, bool bigEndian) const {
    std::string text = bits == kHalfWord ? fetchHalf : fetchWord;
    std::string const order = bigEndian ? "MO_BE" : "MO_LE";
    for (auto place = text.find(kOrder); place != std::string::npos; place = text.find(kOrder)) {
        text.replace(place, kOrder.size(), order);
    }
    return text;
}

const Emulator& qemuNames() {
    static const Emulator names{.constantFn = "tcg_constant_i32",
                                .tempFn = "tcg_temp_new_i32",
                                .env = "tcg_env",
                                .globalBase = "tcg_env",
                                .labelType = "TCGLabel *",
                                .blockExit = "tcg_gen_lookup_and_goto_ptr();",
                                .fetchWord = "translator_ldl_end(cpu_env(cs), base, ctx->pc, {order})",
                                .fetchHalf = "translator_lduw_end(cpu_env(cs), base, ctx->pc, {order})",
                                .freeFn = {}};
    return names;
}

const Emulator& tlibNames() {
    static const Emulator names{.constantFn = "tcg_const_local_i32",
                               .tempFn = "tcg_temp_local_new_i32",
                                .env = "cpu_env",
                                .globalBase = "TCG_AREG0",
                                .labelType = "int ",
                                .blockExit = "gen_exit_tb_no_chaining(ctx->base.tb);",
                                .fetchWord = "ldl_code(ctx->pc)",
                                .fetchHalf = "lduw_code(ctx->pc)",
                                .freeFn = "tcg_temp_free_i32"};
    return names;
}

} // namespace ptsim
