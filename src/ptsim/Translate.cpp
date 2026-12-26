// translate.c: each instruction's semantics as TCG. Every value is computed
// into a temporary first, reading the state as it was before the
// instruction; then the effects are committed, traps first, then stores,
// then writes, then the jump (SPEC-SEM-7).

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <ios>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Semantics.h"

#include "DecodeTree.h"
#include "ptasm/cpu/SystemFile.h"

#include "Emulator.h"
#include "QemuTarget.h"

namespace ptsim {
namespace {

constexpr int kWord = 32;
constexpr int kBitsPerByte = 8;
constexpr int kHalfWord = 16;
constexpr int kNamesPerLine = 8; // in translate_init's list of register names

// A value: a TCGv_i32 expression and its width. `fresh` is a temporary of
// the instruction's own, which nothing writes again; anything else (a
// register's global) is copied before it is kept for the commit.
struct Value {
    std::string expr;
    int width{};
    bool fresh = false;
};

// What is committed after every value is computed: one line of C, or the
// effects under a condition.
struct Effect {
    enum class Kind : std::uint8_t { trap, store, write, jump, branch };
    Kind kind = Kind::write;
    std::string code;
    std::string condition; ///< branch: a temporary, 0 or 1
    std::vector<Effect> inner; ///< branch: what it guards
};

// NOLINTNEXTLINE(misc-no-recursion): effects nest under conditions.
bool holds(const std::vector<Effect>& effects, Effect::Kind kind) {
    // NOLINTNEXTLINE(misc-no-recursion): effects nest under conditions.
    return std::ranges::any_of(effects, [kind](const Effect& effect) {
        return effect.kind == kind || (effect.kind == Effect::Kind::branch && holds(effect.inner, kind));
    });
}

const std::map<std::string, std::string>& binaryOps() {
    static const std::map<std::string, std::string> table = {
    {"add", "add"},   {"sub", "sub"},   {"mul", "mul"},   {"and", "and"},   {"or", "or"},     {"xor", "xor"},
    {"andn", "andc"}, {"orn", "orc"},   {"xnor", "eqv"},  {"shl", "shl"},   {"srl", "shr"},   {"sra", "sar"},
    {"rotl", "rotl"}, {"rotr", "rotr"}, {"smin", "smin"}, {"smax", "smax"}, {"umin", "umin"}, {"umax", "umax"},
};
    return table;
}
const std::map<std::string, std::string>& unaryOps() {
    static const std::map<std::string, std::string> table = {{"neg", "neg"}, {"not", "not"}, {"abs", "abs"}, {"ctpop", "ctpop"}};
    return table;
}
// Operations whose result can leave a narrower width: masked back to it.
const std::set<std::string>& spills() {
    static const std::set<std::string> table = {"add", "sub", "mul", "shl", "neg", "not", "orn", "xnor"};
    return table;
}
// Operations only written for the full width.
const std::set<std::string>& fullWidth() {
    static const std::set<std::string> table = {"sra",   "rotl",   "rotr",  "smin",  "smax",   "abs",
                                          "sdiv",  "srem",   "mulhs", "mulhu", "mulhsu", "ctlz",
                                          "cttz",  "bswap",  "saddo", "ssubo", "smulo",  "umulo",
                                          "uaddo_carry", "saddo_carry", "usubo_carry", "ssubo_carry"};
    return table;
}
const std::map<std::string, std::string>& conditions() {
    static const std::map<std::string, std::string> table = {
    {"eq", "EQ"}, {"ne", "NE"}, {"lt", "LT"},   {"le", "LE"},   {"gt", "GT"},
    {"ge", "GE"}, {"ult", "LTU"}, {"ule", "LEU"}, {"ugt", "GTU"}, {"uge", "GEU"},
};
    return table;
}
const std::map<std::string, std::string>& loads() {
    static const std::map<std::string, std::string> table = {{"u8", "MO_UB"},  {"s8", "MO_SB"},  {"u16", "MO_UW"},
                                                   {"s16", "MO_SW"}, {"u32", "MO_UL"}, {"s32", "MO_SL"}};
    return table;
}
const std::map<std::string, std::string>& stores() {
    static const std::map<std::string, std::string> table = {{"8", "MO_UB"}, {"16", "MO_UW"}, {"32", "MO_UL"}};
    return table;
}

// One instruction's trans_ function.
class Instruction {
public:
    Instruction(const QemuTarget& target, const DecodedInstruction& decoded, Problems& problems,
                const Emulator& emulator)
        : target(&target), decoded(&decoded), problems(&problems), emulator(&emulator) {}

    std::string text();

private:
    Value value(const ptasm::SemNode& node);
    Value name(const std::string& name);
    Value field(const std::string& name);
    Value call(const ptasm::SemNode& node);
    std::optional<Value> arithmetic(const std::string& operation, const std::vector<Value>& args, int width);
    std::optional<Value> carries(const std::string& operation, const std::vector<Value>& args, int width);
    std::string signedOverflow(const std::string& operation, const std::vector<Value>& args);
    std::string doubleCarry(const std::string& operation, const std::vector<Value>& args);
    std::string simpleBit(const std::string& operation, const std::vector<Value>& args, int width);
    void binary(const std::string& operation, const std::string& into, const std::string& first, const std::string& second);
    std::optional<Value> bits(const std::string& operation, const std::vector<ptasm::SemNode>& nodes,
                              const std::vector<Value>& args, int width);
    Value division(const std::string& operation, const Value& left, const Value& right);
    Value compare(const ptasm::SemNode& node);
    void helper(const ptasm::SemNode& node);
    void hoist(const std::string& before, int first);
    void privilegeCheck(const std::string& mode, std::ostringstream& function);
    struct FieldPlace {
        const TargetRegister* reg;
        int hi;
        int lo;
    };
    [[nodiscard]] std::optional<FieldPlace> fieldPlace(const std::string& name) const;
    [[nodiscard]] std::string memOp(const std::string& access, const std::string& size) const;
    Value load(const std::string& kind, const Value& address);
    Value registerAt(const std::vector<ptasm::SemNode>& args);
    Value spaceAddress(const std::vector<ptasm::SemNode>& args, std::string& space);

    void statement(const ptasm::SemNode& node, std::vector<Effect>& into);
    void write(const ptasm::SemNode& set, std::vector<Effect>& into);
    void commit(const std::vector<Effect>& effects, const std::set<Effect::Kind>& kinds);

    std::string temp();
    Value fresh(const Value& value);
    std::string konst(const std::string& value);
    Value constant(uint64_t number) { return {.expr = konst(hex(number & mask(kWord))), .width = kWord}; }
    Value narrow(Value value);
    void line(const std::string& code) { body << std::string(static_cast<size_t>(indent) * 4, ' ') << code << '\n'; }
    Value fail(const std::string& what);
    [[nodiscard]] std::string registerNumber(const std::string& name) const;
    void reserved(std::ostringstream& function);
    static std::string pcPlus(int bytes) {
        return bytes == 0 ? std::string("ctx->pc") : "ctx->pc + " + std::to_string(bytes);
    }
    int bytes() const { return decoded->width / kBitsPerByte; }
    const ptasm::Encoding& encoding() const { return *decoded->encoding; }

    const QemuTarget* target;
    const DecodedInstruction* decoded;
    Problems* problems;
    const Emulator* emulator;
    std::vector<std::string> made; ///< every temporary the body makes, to release at its end
    std::ostringstream body;
    int indent = 1;
    int temps = 0;
    int labels = 0;
    std::map<std::string, Value> temporaries;
    bool endsBlock = false;
};

Value Instruction::fail(const std::string& what) {
    problems->emplace_back("instruction '" + decoded->mnemonic + "' form '" + ptasm::formText(decoded->form) + "': " + what);
    return constant(0);
}

std::string Instruction::temp() {
    std::string name = "t" + std::to_string(temps++);
    line("TCGv_i32 " + name + " = " + emulator->tempFn + "();");
    made.push_back(name);
    return name;
}

// A constant's expression. Where the emulator releases temporaries, each
// constant is one of them (tlib's allocates), declared where it is first
// used and released at the body's end with the rest.
std::string Instruction::konst(const std::string& value) {
    if (emulator->freeFn.empty()) {
        return emulator->constant(value);
    }
    std::string name = "t" + std::to_string(temps++);
    line("TCGv_i32 " + name + " = " + emulator->constant(value) + ";");
    made.push_back(name);
    return name;
}

// The temporaries an `if` body made, from `first` on, declared before
// its branch and set to 0 there: the commit reads them under the same
// condition, and TCG's optimizer may drop the body when the condition is
// constant, so each must be written on every path. A constant made there
// is set where it was declared.
void Instruction::hoist(const std::string& before, int first) {
    std::string inner = body.str().substr(before.size());
    std::string declared;
    std::string const pad(static_cast<size_t>(indent) * 4, ' ');
    std::string const made_new = emulator->tempFn + "();";
    for (int number = first; number < temps; ++number) {
        std::string const name = "t" + std::to_string(number);
        std::string const start = std::format("{}TCGv_i32 {} = ", pad, name);
        if (auto const found = inner.find(start); found != std::string::npos) {
            auto const end = inner.find('\n', found);
            std::string const made_with = inner.substr(found + start.size(), end - found - start.size());
            if (made_with != made_new) {
                std::string const open = emulator->constantFn + "(";
                std::string const argument = made_with.substr(open.size(), made_with.size() - open.size() - 2);
                inner.replace(found, end - found, std::format("{}tcg_gen_movi_i32({}, {});", pad, name, argument));
            } else {
                inner.erase(found, end + 1 - found);
            }
        }
        declared += std::format("{}{}\n{}tcg_gen_movi_i32({}, 0);\n", start, made_new, pad, name);
    }
    body.str(before + declared + inner);
    body.seekp(0, std::ios_base::end);
}

Value Instruction::fresh(const Value& value) {
    if (value.fresh) {
        return value;
    }
    std::string const copy = temp();
    line("tcg_gen_mov_i32(" + copy + ", " + value.expr + ");");
    return {.expr = copy, .width = value.width, .fresh = true};
}

// The value cut to its width, when an operation may have carried past it.
Value Instruction::narrow(Value value) {
    if (value.width < kWord) {
        line("tcg_gen_andi_i32(" + value.expr + ", " + value.expr + ", " + hex(mask(value.width)) + ");");
    }
    return value;
}

// NOLINTNEXTLINE(misc-no-recursion): values nest.
Value Instruction::value(const ptasm::SemNode& node) {
    switch (node.kind) {
    case ptasm::SemNode::Kind::number:
        return constant(static_cast<uint64_t>(node.number));
    case ptasm::SemNode::Kind::name:
        return name(node.name);
    case ptasm::SemNode::Kind::call:
        return call(node);
    }
    return fail("a value ptsim can't read");
}

// A register field's number: the field, plus its class's first register
// (a class's registers are otherwise at their own numbers).
std::string Instruction::registerNumber(const std::string& name) const {
    const ptasm::FieldDef* definition = target->isa->field(name);
    int offset = 0;
    if (definition->registerClass && !definition->registerClass->numbers.empty()) {
        auto const& [value, number] = *definition->registerClass->numbers.begin();
        offset = number - static_cast<int>(value);
    }
    return offset == 0 ? "a->" + name : "a->" + name + " + " + std::to_string(offset);
}

// The words this pattern takes and the instruction reserves: a "nonzero"
// field's 0, a register outside its field's class. trans_ refuses them, and
// the decoder goes on to a wider pattern, or calls the word illegal.
void Instruction::reserved(std::ostringstream& function) {
    std::string refused;
    auto const add = [&](const std::string& test) { refused += (refused.empty() ? "" : " || ") + test; };
    for (const std::string& name : decoded->nonzero) {
        add("a->" + name + " == 0");
    }
    for (const auto& [name, part] : encoding().operandFields) {
        const ptasm::FieldDef* field = target->isa->field(name);
        if (field == nullptr || !field->registerClass) {
            continue;
        }
        int width = 0;
        for (const ptasm::FieldPiece& piece : field->pieces) {
            width += piece.bits;
        }
        auto const& registers = *field->registerClass; // NOLINT(bugprone-unchecked-optional-access): checked above
        auto const& numbers = registers.numbers;
        auto const& [low, first] = *numbers.begin();
        uint64_t members = 0;
        for (const auto& [value, number] : numbers) {
            members |= uint64_t{1} << value;
            if (number - static_cast<int>(value) != first - static_cast<int>(low)) {
                fail("register class '" + registers.name + "': ptsim can't number its registers yet");
            }
        }
        if (members != mask(1 << width)) {
            add("!((" + hex(members) + "u >> a->" + name + ") & 1)");
        }
    }
    if (!refused.empty()) {
        function << "    if (" << refused << ") {\n        return false; /* reserved */\n    }\n";
    }
}

// An operand field: a register's value, or the number as the assembler
// writes it (a pcrel field is its target).
Value Instruction::field(const std::string& name) {
    const ptasm::FieldDef* definition = target->isa->field(name);
    if (definition->build == ptasm::Build::reg) {
        return {.expr = "gpr(" + registerNumber(name) + ")", .width = kWord};
    }
    if (definition->build == ptasm::Build::pcrel) {
        return {.expr = konst(pcPlus(target->relAfter ? bytes() : 0) + " + a->" + name), .width = kWord};
    }
    return {.expr = konst("a->" + name), .width = kWord};
}

Value Instruction::name(const std::string& name) {
    std::string const key = lower(name);
    if (key == "pc") {
        return {.expr = konst(pcPlus(0)), .width = kWord};
    }
    if (key == "pc.next") {
        return {.expr = konst(pcPlus(bytes() * (1 + encoding().delaySlot))), .width = kWord};
    }
    if (auto const found = temporaries.find(name); found != temporaries.end()) {
        return found->second;
    }
    if (encoding().operandFields.contains(name)) {
        return field(name);
    }
    for (const TargetFlag& flag : target->flags) {
        if (lower(flag.name) == key) {
            return {.expr = "cpu_flag_" + flag.ident, .width = 1};
        }
    }
    for (const TargetRegister& reg : target->registers) {
        if (lower(reg.name) == key) {
            if (reg.flags) {
                std::string const whole = temp();
                line("gen_get_" + reg.ident + "(" + whole + ");");
                return {.expr = whole, .width = reg.bits, .fresh = true};
            }
            return {.expr = "cpu_reg_" + reg.ident, .width = reg.bits};
        }
    }
    if (auto const general = target->generalNames.find(key); general != target->generalNames.end()) {
        return {.expr = "gpr(" + std::to_string(general->second) + ")", .width = kWord};
    }
    if (key.size() > 1 && key[0] == 'r' && std::ranges::all_of(key.substr(1), ::isdigit)) {
        return {.expr = "gpr(" + key.substr(1) + ")", .width = kWord};
    }
    if (std::optional<FieldPlace> const place = fieldPlace(name)) {
        std::string const whole = temp();
        line((place->reg->flags ? "gen_get_" + place->reg->ident + "(" + whole + ");"
                                : "tcg_gen_mov_i32(" + whole + ", cpu_reg_" + place->reg->ident + ");"));
        std::string const result = temp();
        line("tcg_gen_extract_i32(" + result + ", " + whole + ", " + std::to_string(place->lo) + ", " +
             std::to_string(place->hi - place->lo + 1) + ");");
        return {.expr = result, .width = place->hi - place->lo + 1, .fresh = true};
    }
    return fail("ptsim can't read '" + name + "'");
}

// "REG.FIELD": the register and the field's bits, from the system file.
std::optional<Instruction::FieldPlace> Instruction::fieldPlace(const std::string& name) const {
    auto const dot = name.find('.');
    if (dot == std::string::npos) {
        return std::nullopt;
    }
    const TargetRegister* reg = registerNamed(*target, name.substr(0, dot));
    if (reg == nullptr) {
        return std::nullopt;
    }
    auto const field = reg->fields.find(name.substr(dot + 1));
    if (field == reg->fields.end()) {
        return std::nullopt;
    }
    return FieldPlace{.reg = reg, .hi = field->second.first, .lo = field->second.second};
}

// NOLINTNEXTLINE(misc-no-recursion): values nest.
Value Instruction::call(const ptasm::SemNode& node) {
    std::string const operation = node.name.substr(0, node.name.find('.'));
    std::string const suffix = node.name.find('.') == std::string::npos ? "" : node.name.substr(node.name.find('.') + 1);
    if (operation == "setcc") {
        return compare(node);
    }
    if (operation == "number") {
        return {.expr = konst("a->" + node.args[0].name), .width = kWord};
    }
    if (operation == "reg") {
        return registerAt(node.args);
    }
    std::vector<Value> args;
    args.reserve(node.args.size());
    for (const ptasm::SemNode& arg : node.args) {
        args.push_back(value(arg));
    }
    if (operation == "load") {
        return load(suffix, args[0]);
    }
    int width = 1;
    for (const Value& arg : args) {
        width = std::max(width, arg.width);
    }
    if (!suffix.empty() && std::ranges::all_of(suffix, ::isdigit) && operation != "ncarry" && operation != "halfcarry") {
        width = std::stoi(suffix);
    }
    if (width < kWord && fullWidth().contains(operation)) {
        return fail("'" + node.name + "' at " + std::to_string(width) + " bits: ptsim writes it at " +
                    std::to_string(kWord) + " only");
    }
    if (std::optional<Value> done = arithmetic(operation, args, width)) {
        return *done;
    }
    std::string const named = operation == "ncarry" || operation == "halfcarry" ? node.name : operation;
    if (std::optional<Value> done = carries(named, args, width)) {
        return *done;
    }
    if (std::optional<Value> done = bits(operation, node.args, args, width)) {
        return *done;
    }
    return fail("ptsim can't translate '" + node.name + "' yet");
}

std::optional<Value> Instruction::arithmetic(const std::string& operation, const std::vector<Value>& args, int width) {
    if (auto const binary = binaryOps().find(operation); binary != binaryOps().end()) {
        std::string const result = temp();
        line("tcg_gen_" + binary->second + "_i32(" + result + ", " + args[0].expr + ", " + args[1].expr + ");");
        Value const done{.expr = result, .width = width, .fresh = true};
        return spills().contains(operation) ? narrow(done) : done;
    }
    if (auto const unary = unaryOps().find(operation); unary != unaryOps().end()) {
        std::string const result = temp();
        line("tcg_gen_" + unary->second + "_i32(" + result + ", " + args[0].expr + ");");
        Value const done{.expr = result, .width = width, .fresh = true};
        return spills().contains(operation) ? narrow(done) : done;
    }
    if (operation == "mulhs" || operation == "mulhu" || operation == "mulhsu") {
        std::string const low = temp();
        std::string const high = temp();
        static const std::map<std::string, std::string> kHalves = {
            {"mulhs", "muls2"}, {"mulhu", "mulu2"}, {"mulhsu", "mulsu2"}};
        // tlib has no mulsu2: the unsigned product's high half, less the second
        // operand where the first (the signed one) is negative.
        bool const corrected = operation == "mulhsu" && emulator->tlib();
        std::string const kind = corrected ? "mulu2" : kHalves.at(operation);
        line("tcg_gen_" + kind + "_i32(" + low + ", " + high + ", " + args[0].expr + ", " + args[1].expr + ");");
        if (corrected) {
            std::string const sign = temp();
            line("tcg_gen_sari_i32(" + sign + ", " + args[0].expr + ", 31);");
            binary("and", sign, sign, args[1].expr);
            binary("sub", high, high, sign);
        }
        return Value{.expr = high, .width = width, .fresh = true};
    }
    if (operation == "sdiv" || operation == "srem" || operation == "udiv" || operation == "urem") {
        return division(operation, args[0], args[1]);
    }
    if (operation == "select") {
        std::string const result = temp();
        line("tcg_gen_movcond_i32(TCG_COND_NE, " + result + ", " + args[0].expr + ", " + konst("0") + ", " +
             args[1].expr + ", " + args[2].expr + ");");
        return Value{.expr = result, .width = std::max(args[1].width, args[2].width), .fresh = true};
    }
    return std::nullopt;
}

// A division whose divisor is replaced by 1 where the result isn't
// defined (by 0; the most negative value by -1), so the host never traps.
Value Instruction::division(const std::string& operation, const Value& left, const Value& right) {
    std::string const undefined = temp();
    line("tcg_gen_setcondi_i32(TCG_COND_EQ, " + undefined + ", " + right.expr + ", 0);");
    if (operation[0] == 's') {
        std::string const most = temp();
        std::string const minus = temp();
        line("tcg_gen_setcondi_i32(TCG_COND_EQ, " + most + ", " + left.expr + ", 0x80000000);");
        line("tcg_gen_setcondi_i32(TCG_COND_EQ, " + minus + ", " + right.expr + ", -1);");
        line("tcg_gen_and_i32(" + most + ", " + most + ", " + minus + ");");
        line("tcg_gen_or_i32(" + undefined + ", " + undefined + ", " + most + ");");
    }
    std::string const divisor = temp();
    line("tcg_gen_movcond_i32(TCG_COND_NE, " + divisor + ", " + undefined + ", " + konst("0") + ", " + konst("1") + ", " +
         right.expr + ");");
    static const std::map<std::string, std::string> kOps = {
        {"sdiv", "div"}, {"srem", "rem"}, {"udiv", "divu"}, {"urem", "remu"}};
    std::string const result = temp();
    line("tcg_gen_" + kOps.at(operation) + "_i32(" + result + ", " + left.expr + ", " + divisor + ");");
    return {.expr = result, .width = kWord, .fresh = true};
}

// The carries, borrows, overflows and the other one-bit results.
std::optional<Value> Instruction::carries(const std::string& operation, const std::vector<Value>& args, int width) {
    static const std::set<std::string> kSigned = {"saddo", "saddo_carry", "ssubo", "ssubo_carry"};
    static const std::set<std::string> kDouble = {"uaddo_carry", "usubo_carry", "umulo", "smulo"};
    static const std::set<std::string> kSimple = {"uaddo", "usubo", "ncarry.sub", "zero", "sign", "parity"};
    std::string result;
    if (kSigned.contains(operation)) {
        result = signedOverflow(operation, args);
    } else if (kDouble.contains(operation)) {
        result = doubleCarry(operation, args);
    } else if (kSimple.contains(operation)) {
        result = simpleBit(operation, args, width);
    } else if (operation == "halfcarry.add" || operation == "halfcarry.sub") {
        result = temp();
        std::string const combined = temp();
        binary(operation == "halfcarry.add" ? "add" : "sub", combined, args[0].expr, args[1].expr);
        binary("xor", combined, combined, args[0].expr);
        binary("xor", combined, combined, args[1].expr);
        line("tcg_gen_extract_i32(" + result + ", " + combined + ", 4, 1);");
    } else {
        return std::nullopt;
    }
    return Value{.expr = result, .width = 1, .fresh = true};
}

void Instruction::binary(const std::string& operation, const std::string& into, const std::string& first,
                         const std::string& second) {
    line("tcg_gen_" + operation + "_i32(" + into + ", " + first + ", " + second + ");");
}

// Signed overflow, from the operands' signs and the result's.
std::string Instruction::signedOverflow(const std::string& operation, const std::vector<Value>& args) {
    std::string const result = temp();
    std::string const left = args[0].expr;
    std::string const right = args[1].expr;
    std::string const total = temp();
    std::string const signs = temp();
    std::string const other = temp();
    bool const adds = operation.starts_with("saddo");
    binary(adds ? "add" : "sub", total, left, right);
    if (operation.ends_with("_carry")) {
        binary(adds ? "add" : "sub", total, total, args[2].expr);
    }
    if (adds) {
        binary("xor", signs, total, left);
        binary("xor", other, left, right);
        binary("andc", signs, signs, other);
    } else {
        binary("xor", signs, left, right);
        binary("xor", other, left, total);
        binary("and", signs, signs, other);
    }
    line("tcg_gen_shri_i32(" + result + ", " + signs + ", 31);");
    return result;
}

// A carry or borrow with one in, and a product's overflow: from the
// double-width result's high half.
std::string Instruction::doubleCarry(const std::string& operation, const std::vector<Value>& args) {
    std::string const result = temp();
    std::string const left = args[0].expr;
    std::string const right = args[1].expr;
    std::string const low = temp();
    if (operation == "uaddo_carry" || operation == "usubo_carry") {
        std::string const pair = operation == "uaddo_carry" ? "add2" : "sub2";
        line("tcg_gen_" + pair + "_i32(" + low + ", " + result + ", " + left + ", " + konst("0") + ", " + right +
             ", " + konst("0") + ");");
        line("tcg_gen_" + pair + "_i32(" + low + ", " + result + ", " + low + ", " + result + ", " + args[2].expr +
             ", " + konst("0") + ");");
        line("tcg_gen_andi_i32(" + result + ", " + result + ", 1);");
        return result;
    }
    std::string const high = temp();
    line("tcg_gen_" + std::string(operation == "umulo" ? "mulu2" : "muls2") + "_i32(" + low + ", " + high + ", " +
         left + ", " + right + ");");
    if (operation == "umulo") {
        line("tcg_gen_setcondi_i32(TCG_COND_NE, " + result + ", " + high + ", 0);");
    } else {
        line("tcg_gen_sari_i32(" + low + ", " + low + ", 31);");
        line("tcg_gen_setcond_i32(TCG_COND_NE, " + result + ", " + high + ", " + low + ");");
    }
    return result;
}

// A carry or borrow without one in, and the tests of one value.
std::string Instruction::simpleBit(const std::string& operation, const std::vector<Value>& args, int width) {
    std::string const result = temp();
    std::string const left = args[0].expr;
    std::string const right = args.size() > 1 ? args[1].expr : std::string();
    if (operation == "uaddo") {
        std::string const sum = temp();
        binary("add", sum, left, right);
        if (width < kWord) {
            line("tcg_gen_extract_i32(" + result + ", " + sum + ", " + std::to_string(width) + ", 1);");
        } else {
            line("tcg_gen_setcond_i32(TCG_COND_LTU, " + result + ", " + sum + ", " + left + ");");
        }
    } else if (operation == "usubo" || operation == "ncarry.sub") {
        line("tcg_gen_setcond_i32(TCG_COND_" + std::string(operation == "usubo" ? "LTU" : "GEU") + ", " + result +
             ", " + left + ", " + right + ");");
    } else if (operation == "zero") {
        line("tcg_gen_setcondi_i32(TCG_COND_EQ, " + result + ", " + left + ", 0);");
    } else if (operation == "sign") {
        line("tcg_gen_extract_i32(" + result + ", " + left + ", " + std::to_string(args[0].width - 1) + ", 1);");
    } else {
        line("tcg_gen_andi_i32(" + result + ", " + left + ", 0xff);");
        line("tcg_gen_ctpop_i32(" + result + ", " + result + ");");
        line("tcg_gen_andi_i32(" + result + ", " + result + ", 1);");
        line("tcg_gen_xori_i32(" + result + ", " + result + ", 1);");
    }
    return result;
}

// Extensions, bit fields, counts and byte orders.
std::optional<Value> Instruction::bits(const std::string& operation, const std::vector<ptasm::SemNode>& nodes,
                                       const std::vector<Value>& args, int width) {
    static const std::set<std::string> kKnown = {"sext", "zext", "trunc", "extract", "deposit",
                                                 "ctlz", "cttz", "bswap"};
    if (!kKnown.contains(operation)) {
        return std::nullopt;
    }
    std::string const result = temp();
    if (operation == "sext" || operation == "zext" || operation == "trunc") {
        std::string const from = std::to_string(width);
        line("tcg_gen_" + std::string(operation == "sext" ? "sextract" : "extract") + "_i32(" + result + ", " +
             args[0].expr + ", 0, " + from + ");");
        return Value{.expr = result, .width = operation == "trunc" ? width : kWord, .fresh = true};
    }
    if (operation == "extract" || operation == "deposit") {
        size_t const first = operation == "extract" ? 1 : 2;
        if (nodes[first].kind != ptasm::SemNode::Kind::number || nodes[first + 1].kind != ptasm::SemNode::Kind::number) {
            return fail("'" + operation + "' with a field that isn't a number: ptsim writes constant fields only");
        }
        std::string const lsb = std::to_string(nodes[first].number);
        std::string const count = std::to_string(nodes[first + 1].number);
        if (operation == "extract") {
            line("tcg_gen_extract_i32(" + result + ", " + args[0].expr + ", " + lsb + ", " + count + ");");
            return Value{.expr = result, .width = static_cast<int>(nodes[2].number), .fresh = true};
        }
        line("tcg_gen_deposit_i32(" + result + ", " + args[0].expr + ", " + args[1].expr + ", " + lsb + ", " + count +
             ");");
        return Value{.expr = result, .width = args[0].width, .fresh = true};
    }
    if (operation == "ctlz" || operation == "cttz") {
        line("tcg_gen_" + std::string(operation == "ctlz" ? "clzi" : "ctzi") + "_i32(" + result + ", " +
             args[0].expr + ", 32);");
        return Value{.expr = result, .width = kWord, .fresh = true};
    }
    line("tcg_gen_bswap32_i32(" + result + ", " + args[0].expr + ");");
    return Value{.expr = result, .width = kWord, .fresh = true};
}

// NOLINTNEXTLINE(misc-no-recursion): values nest.
Value Instruction::compare(const ptasm::SemNode& node) {
    Value left = value(node.args[0]);
    Value right = value(node.args[1]);
    auto const condition = conditions().find(node.args[2].name);
    if (condition == conditions().end()) {
        return fail("no condition '" + node.args[2].name + "'");
    }
    int const width = std::max(left.width, right.width);
    bool const isSigned = condition->second.back() != 'U' && condition->first != "eq" && condition->first != "ne";
    if (isSigned && width < kWord) {
        for (Value* side : {&left, &right}) {
            std::string const extended = temp();
            line("tcg_gen_sextract_i32(" + extended + ", " + side->expr + ", 0, " + std::to_string(width) + ");");
            *side = {.expr = extended, .width = kWord, .fresh = true};
        }
    }
    std::string const result = temp();
    line("tcg_gen_setcond_i32(TCG_COND_" + condition->second + ", " + result + ", " + left.expr + ", " + right.expr +
         ");");
    return {.expr = result, .width = 1, .fresh = true};
}

// A load's or store's MemOp: the byte order, its size, and MO_ALIGN when
// the system file traps a misaligned one.
std::string Instruction::memOp(const std::string& access, const std::string& size) const {
    std::string memop = std::string(target->bigEndian ? "MO_BE" : "MO_LE") + " | " + size;
    if (target->system) {
        const ptasm::Misaligned& misaligned = target->system->misaligned;
        if ((access == "load" ? misaligned.load : misaligned.store) != "allow" && size != "MO_UB" && size != "MO_SB") {
            memop += " | MO_ALIGN";
        }
    }
    return memop;
}

Value Instruction::load(const std::string& kind, const Value& address) {
    auto const memop = loads().find(kind);
    if (memop == loads().end()) {
        return fail("ptsim can't load '" + kind + "'");
    }
    std::string const result = temp();
    line("tcg_gen_qemu_ld_i32(" + result + ", " + address.expr + ", ctx->mem_idx, " +
         memOp("load", memop->second) + ");");
    return {.expr = result, .width = kWord, .fresh = true};
}

// reg(space, a)'s address, cut to the space's width.
// NOLINTNEXTLINE(misc-no-recursion): values nest.
Value Instruction::spaceAddress(const std::vector<ptasm::SemNode>& args, std::string& space) {
    space = args[0].name;
    auto const found = target->spaces.find(space);
    if (found == target->spaces.end()) {
        return fail("no register space '" + space + "'");
    }
    Value const address = value(args[1]);
    std::string const cut = temp();
    line("tcg_gen_andi_i32(" + cut + ", " + address.expr + ", " + hex(mask(found->second)) + ");");
    return {.expr = cut, .width = kWord, .fresh = true};
}

// NOLINTNEXTLINE(misc-no-recursion): values nest.
Value Instruction::registerAt(const std::vector<ptasm::SemNode>& args) {
    std::string space;
    Value const address = spaceAddress(args, space);
    std::string const result = temp();
    line("gen_helper_" + space + "_read(" + result + ", " + emulator->env + ", " + address.expr + ");");
    return {.expr = result, .width = kWord, .fresh = true};
}

// NOLINTNEXTLINE(misc-no-recursion): statements nest under if.
void Instruction::statement(const ptasm::SemNode& node, std::vector<Effect>& into) {
    const std::string& kind = node.name;
    if (kind == "set") {
        write(node, into);
    } else if (kind == "if") {
        Value const condition = fresh(value(node.args[0]));
        std::string const skip = "skip" + std::to_string(labels++);
        std::string const before = body.str();
        int const first = temps;
        line(emulator->labelType + skip + " = gen_new_label();");
        line("tcg_gen_brcondi_i32(TCG_COND_EQ, " + condition.expr + ", 0, " + skip + ");");
        Effect branch{.kind = Effect::Kind::branch, .code = {}, .condition = condition.expr, .inner = {}};
        for (size_t index = 1; index < node.args.size(); ++index) {
            statement(node.args[index], branch.inner);
        }
        line("gen_set_label(" + skip + ");");
        hoist(before, first);
        into.push_back(std::move(branch));
    } else if (kind.starts_with("store.")) {
        auto const memop = stores().find(kind.substr(kind.find('.') + 1));
        if (memop == stores().end()) {
            fail("ptsim can't write '" + kind + "'");
            return;
        }
        Value const address = fresh(value(node.args[0]));
        Value const stored = fresh(value(node.args[1]));
        into.push_back({.kind = Effect::Kind::store,
                        .code = "tcg_gen_qemu_st_i32(" + stored.expr + ", " + address.expr + ", ctx->mem_idx, " +
                                memOp("store", memop->second) + ");",
                        .condition = {},
                        .inner = {}});
    } else if (kind == "trap") {
        into.push_back({.kind = Effect::Kind::trap,
                        .code = "gen_raise(ctx, " + exceptionMacro(*target, node.args[0].name) + ");",
                        .condition = {},
                        .inner = {}});
    } else if (kind == "fence") {
        into.push_back({.kind = Effect::Kind::store, .code = "tcg_gen_mb(TCG_MO_ALL | TCG_BAR_SC);", .condition = {}, .inner = {}});
    } else if (kind == "helper") {
        helper(node);
    } else {
        fail("ptsim can't translate '" + kind + "' yet");
    }
}

// A privileged instruction: below its mode (the highest for ""), the
// system file's violation is raised before anything is done.
void Instruction::privilegeCheck(const std::string& mode, std::ostringstream& function) {
    if (!target->system || target->system->privilege.modes.empty()) {
        fail("a privileged instruction needs the system file's privilege modes");
        return;
    }
    const std::map<std::string, int64_t>& modes = target->system->privilege.modes;
    int64_t lowest = 0;
    if (mode.empty()) {
        for (const auto& [name, value] : modes) {
            lowest = std::max(lowest, value);
        }
    } else if (auto const found = modes.find(mode); found != modes.end()) {
        lowest = found->second;
    } else {
        fail("no privilege mode '" + mode + "'");
        return;
    }
    std::string limit = emulator->constant(std::to_string(lowest));
    if (!emulator->freeFn.empty()) {
        limit = "t" + std::to_string(temps++);
        function << "    TCGv_i32 " << limit << " = " << emulator->constant(std::to_string(lowest)) << ";\n";
        made.push_back(limit);
    }
    function << "    gen_helper_check_mode(" << emulator->env << ", " << limit << ");\n";
}

// A declared helper (SPEC-SEM-10), written by hand for each writer: the
// ones ptsim knows. `wfi` waits for an interrupt, which a CPU may do as a
// no-op (RISC-V's privileged spec allows it); `fence_i` makes the
// instructions written since visible, so the block ends after it and the
// next is translated afresh.
void Instruction::helper(const ptasm::SemNode& node) {
    std::string const name = node.args.empty() ? std::string() : node.args[0].name;
    if (name == "wfi") {
        line("/* helper(wfi): a no-op, as an implementation may make it */");
    } else if (name == "fence_i") {
        line("/* helper(fence_i): the block ends, so what was written is translated afresh */");
        endsBlock = true;
    } else {
        fail("ptsim has no helper '" + name + "'");
    }
}

// NOLINTNEXTLINE(misc-no-recursion): values nest.
void Instruction::write(const ptasm::SemNode& set, std::vector<Effect>& into) {
    const ptasm::SemNode& place = set.args[0];
    const ptasm::SemNode& node = set.args[1];
    if (place.kind == ptasm::SemNode::Kind::call) {
        std::string space;
        Value const address = spaceAddress(place.args, space);
        Value const written = fresh(value(node));
        into.push_back({.kind = Effect::Kind::write,
                        .code = "gen_helper_" + space + "_write(" + emulator->env + ", " + address.expr + ", " + written.expr + ");",
                        .condition = {},
                        .inner = {}});
        endsBlock = true;
        return;
    }
    const std::string& name = place.name;
    std::string const key = lower(name);
    Value const written = value(node);
    if (key.size() > 1 && key[0] == 't' && std::ranges::all_of(key.substr(1), ::isdigit) &&
        !encoding().operandFields.contains(name)) {
        temporaries[name] = written;
        return;
    }
    Value const kept = fresh(written);
    auto effect = [&](Effect::Kind kind, const std::string& code) {
        into.push_back({.kind = kind, .code = code, .condition = {}, .inner = {}});
    };
    if (key == "pc") {
        effect(Effect::Kind::jump, "tcg_gen_mov_i32(cpu_jmp_pc, " + kept.expr + ");");
        return;
    }
    if (encoding().operandFields.contains(name)) {
        effect(Effect::Kind::write, "gen_set_gpr(" + registerNumber(name) + ", " + kept.expr + ");");
        return;
    }
    for (const TargetFlag& flag : target->flags) {
        if (lower(flag.name) == key) {
            effect(Effect::Kind::write, kept.width == 1 ? "tcg_gen_mov_i32(cpu_flag_" + flag.ident + ", " + kept.expr + ");"
                                                        : "tcg_gen_andi_i32(cpu_flag_" + flag.ident + ", " + kept.expr + ", 1);");
            return;
        }
    }
    for (const TargetRegister& reg : target->registers) {
        if (lower(reg.name) == key) {
            effect(Effect::Kind::write, "gen_set_" + reg.ident + "(" + kept.expr + ");");
            return;
        }
    }
    if (auto const general = target->generalNames.find(key); general != target->generalNames.end()) {
        effect(Effect::Kind::write, "gen_set_gpr(" + std::to_string(general->second) + ", " + kept.expr + ");");
        return;
    }
    if (std::optional<FieldPlace> const place = fieldPlace(name)) {
        // Deposited into the register as it is when the write is committed,
        // so several fields written by one instruction all land.
        const TargetRegister& reg = *place->reg;
        effect(Effect::Kind::write,
               "{\n        TCGv_i32 whole = " + emulator->tempFn + "();\n\n        " +
                   (reg.flags ? "gen_get_" + reg.ident + "(whole);" : "tcg_gen_mov_i32(whole, cpu_reg_" + reg.ident + ");") +
                   "\n        tcg_gen_deposit_i32(whole, whole, " + kept.expr + ", " + std::to_string(place->lo) + ", " +
                   std::to_string(place->hi - place->lo + 1) + ");\n        gen_set_" + reg.ident + "(whole);\n" +
                   (emulator->freeFn.empty() ? std::string() : "        " + emulator->release("whole") + "\n") + "    }");
        return;
    }
    if (key.size() > 1 && key[0] == 'r' && std::ranges::all_of(key.substr(1), ::isdigit)) {
        effect(Effect::Kind::write, "gen_set_gpr(" + key.substr(1) + ", " + kept.expr + ");");
        return;
    }
    fail("ptsim can't write '" + name + "'");
}

// The effects of the kinds given, each under its condition.
// NOLINTNEXTLINE(misc-no-recursion): effects nest under conditions.
void Instruction::commit(const std::vector<Effect>& effects, const std::set<Effect::Kind>& kinds) {
    for (const Effect& effect : effects) {
        if (effect.kind != Effect::Kind::branch) {
            if (kinds.contains(effect.kind)) {
                line(effect.code);
            }
            continue;
        }
        if (std::ranges::none_of(kinds, [&](Effect::Kind kind) { return holds(effect.inner, kind); })) {
            continue;
        }
        std::string const skip = "skip" + std::to_string(labels++);
        line("{");
        ++indent;
        line(emulator->labelType + skip + " = gen_new_label();");
        line("tcg_gen_brcondi_i32(TCG_COND_EQ, " + effect.condition + ", 0, " + skip + ");");
        commit(effect.inner, kinds);
        line("gen_set_label(" + skip + ");");
        --indent;
        line("}");
    }
}

std::string Instruction::text() {
    const ptasm::Encoding& form = encoding();
    std::ostringstream function;
    function << "static bool trans_" << decoded->pattern << "(DisasContext *ctx, arg_" << decoded->pattern
             << " *a)\n{\n";
    if (!form.semantics) {
        function << "    /* " << decoded->mnemonic << ": the machine file gives it no semantics */\n"
                 << "    return false;\n}\n";
        return function.str();
    }
    function << "    /* " << decoded->mnemonic << ": " << *form.semantics << " */\n";
    reserved(function);
    if (form.privileged) {
        privilegeCheck(*form.privileged, function);
    }
    std::string error;
    std::optional<std::vector<ptasm::SemNode>> const statements = ptasm::parseSemantics(*form.semantics, error);
    if (!statements) {
        fail(error);
        return {};
    }
    std::vector<Effect> effects;
    for (const ptasm::SemNode& node : *statements) {
        statement(node, effects);
    }
    bool const alwaysTraps = std::ranges::any_of(effects, [](const Effect& effect) { return effect.kind == Effect::Kind::trap; });
    commit(effects, {Effect::Kind::trap});
    if (alwaysTraps) {
        line("ctx->base.is_jmp = DISAS_NORETURN;");
    } else {
        commit(effects, {Effect::Kind::store});
        commit(effects, {Effect::Kind::write});
        if (holds(effects, Effect::Kind::jump)) {
            line("tcg_gen_movi_i32(cpu_jmp_pc, " + pcPlus(bytes() * (1 + form.delaySlot)) + ");");
            commit(effects, {Effect::Kind::jump});
            line("ctx->delay = " + std::to_string(form.delaySlot + 1) + ";");
        }
        if (endsBlock) {
            line("if (ctx->base.is_jmp == DISAS_NEXT) {");
            line("    ctx->base.is_jmp = DISAS_UPDATE;");
            line("}");
        }
    }
    function << body.str();
    for (const std::string& temporary : made) {
        if (!emulator->freeFn.empty()) {
            function << "    " << emulator->release(temporary) << "\n";
        }
    }
    function << "    return true;\n}\n";
    return function.str();
}

// The shifts the decoder's fields call for: a field whose value starts
// above bit 0 (`!function=ex_shift_2`).
std::set<int> fieldShifts(const QemuTarget& target) {
    std::set<int> shifts;
    for (const DecodedInstruction& instruction : target.instructions) {
        for (const auto& [name, part] : instruction.encoding->operandFields) {
            const ptasm::FieldDef* field = target.isa->field(name);
            if (field == nullptr || field->pieces.empty()) {
                continue;
            }
            int lowest = field->pieces.front().valueLsb;
            for (const ptasm::FieldPiece& piece : field->pieces) {
                lowest = std::min(lowest, piece.valueLsb);
            }
            if (lowest != 0) {
                shifts.insert(lowest);
            }
        }
    }
    return shifts;
}

// gen_set_<REG>: a write to a register as the CPU makes it, its read-only
// and fixed bits kept, then `body`, which stores `value`.
void writeSet(std::ostringstream& text, const Emulator& emulator, const TargetRegister& reg, const std::string& body) {
    text << "static inline void gen_set_" << reg.ident << "(TCGv_i32 value)\n{\n";
    if (reg.readOnly) {
        text << "    /* read-only: a write leaves it unchanged */\n}\n\n";
        return;
    }
    if (reg.kept != 0 || reg.fixedMask != 0) {
        text << "    TCGv_i32 put = " << emulator.tempFn << "();\n\n";
        std::string from = "value";
        if (reg.kept != 0) {
            text << "    TCGv_i32 old = " << emulator.tempFn << "();\n\n"
                 << (reg.flags ? "    gen_get_" + reg.ident + "(old);\n" : "    tcg_gen_mov_i32(old, cpu_reg_" + reg.ident + ");\n")
                 << "    tcg_gen_andi_i32(put, value, " << hex(~reg.kept & mask(reg.bits)) << ");\n"
                 << "    tcg_gen_andi_i32(old, old, " << hex(reg.kept) << ");\n"
                 << "    tcg_gen_or_i32(put, put, old);\n";
            from = "put";
        }
        if (reg.fixedMask != 0) {
            text << "    tcg_gen_andi_i32(put, " << from << ", " << hex(~reg.fixedMask & mask(reg.bits)) << ");\n"
                 << "    tcg_gen_ori_i32(put, put, " << hex(reg.fixedValue) << ");\n";
        }
        text << "    value = put;\n";
    }
    text << body;
    if (!emulator.freeFn.empty() && (reg.kept != 0 || reg.fixedMask != 0)) {
        text << "    " << emulator.release("put") << "\n";
        if (reg.kept != 0) {
            text << "    " << emulator.release("old") << "\n";
        }
    }
    text << "}\n\n";
}

// Each named register's gen_set, and a flags register's gen_get, which
// joins its flags kept apart.
void writeRegisterAccess(std::ostringstream& text, const QemuTarget& target, const Emulator& emulator) {
    for (const TargetRegister& reg : target.registers) {
        if (!reg.named) {
            continue; // reached only through its space's helpers
        }
        if (!reg.flags) {
            writeSet(text, emulator, reg, "    tcg_gen_mov_i32(cpu_reg_" + reg.ident + ", value);\n");
            continue;
        }
        uint64_t flagBits = 0;
        text << "/* " << reg.name << ": its flags are kept apart, each 0 or 1. */\n"
             << "static inline void gen_get_" << reg.ident << "(TCGv_i32 out)\n{\n"
             << "    tcg_gen_mov_i32(out, cpu_reg_" << reg.ident << ");\n";
        for (const TargetFlag& flag : target.flags) {
            if (flag.reg == reg.name) {
                text << "    tcg_gen_deposit_i32(out, out, cpu_flag_" << flag.ident << ", " << flag.bit << ", 1);\n";
                flagBits |= uint64_t{1} << static_cast<unsigned>(flag.bit);
            }
        }
        text << "}\n\n";
        std::string body;
        for (const TargetFlag& flag : target.flags) {
            if (flag.reg == reg.name) {
                body += "    tcg_gen_extract_i32(cpu_flag_" + flag.ident + ", value, " + std::to_string(flag.bit) + ", 1);\n";
            }
        }
        body += "    tcg_gen_andi_i32(cpu_reg_" + reg.ident + ", value, " + hex(mask(reg.bits) & ~flagBits) + ");\n";
        writeSet(text, emulator, reg, body);
    }
}

// tlib's constants are temporaries: a register that reads as a constant
// has one made before each instruction and released after it.
void writeGprConstants(std::ostringstream& text, const QemuTarget& target, const Emulator& emulator) {
    std::ostringstream make;
    std::ostringstream drop;
    for (const auto& [number, value] : target.constants) {
        std::string const name = "gpr_constant_" + std::to_string(number);
        text << "static TCGv_i32 " << name << ";\n";
        make << "    " << name << " = " << emulator.constant(hex(value & mask(kWord))) << ";\n";
        drop << "    " << emulator.release(name) << "\n";
    }
    text << "\nstatic inline void gen_gpr_constants_new(void)\n{\n" << make.str() << "}\n\n"
         << "static inline void gen_gpr_constants_free(void)\n{\n" << drop.str() << "}\n\n";
}

// The globals, and the functions every instruction's translation calls.
void writeState(std::ostringstream& text, const QemuTarget& target, const Emulator& emulator) {
    text << "static TCGv_i32 cpu_pc;\nstatic TCGv_i32 cpu_jmp_pc;\nstatic TCGv_i32 cpu_delay;\n"
         << "static TCGv_i32 cpu_gpr[" << target.regCount << "];\n";
    for (const TargetFlag& flag : target.flags) {
        text << "static TCGv_i32 cpu_flag_" << flag.ident << ";\n";
    }
    for (const TargetRegister& reg : target.registers) {
        if (reg.named) {
            text << "static TCGv_i32 cpu_reg_" << reg.ident << ";\n";
        }
    }
    text << "\nvoid " << (emulator.tlib() ? std::string() : target.name + "_") << "translate_init(void)\n{\n"
         << "    static const char * const names[" << target.regCount << "] = {\n";
    for (int number = 0; number < target.regCount; ++number) {
        text << (number % kNamesPerLine == 0 ? "        " : " ") << "\"r" << number << "\",";
        if (number % kNamesPerLine == kNamesPerLine - 1 || number + 1 == target.regCount) {
            text << '\n';
        }
    }
    text << "    };\n\n";
    auto global = [&](const std::string& variable, const std::string& field, const std::string& name) {
        text << "    " << variable << " = tcg_global_mem_new_i32(" << emulator.globalBase << ", offsetof(CPUArchState, " << field << "), \""
             << name << "\");\n";
    };
    global("cpu_pc", "pc", "pc");
    global("cpu_jmp_pc", "jmp_pc", "jmp_pc");
    global("cpu_delay", "delay", "delay");
    for (const TargetFlag& flag : target.flags) {
        global("cpu_flag_" + flag.ident, "flag_" + flag.ident, flag.name);
    }
    for (const TargetRegister& reg : target.registers) {
        if (reg.named) {
            global("cpu_reg_" + reg.ident, "reg_" + reg.ident, reg.name);
        }
    }
    text << "    for (int i = 0; i < " << target.regCount << "; i++) {\n"
         << "        cpu_gpr[i] = tcg_global_mem_new_i32(" << emulator.globalBase << ", offsetof(CPUArchState, gpr[i]), names[i]);\n"
         << "    }\n}\n\n";

    if (emulator.tlib()) {
        writeGprConstants(text, target, emulator);
    }
    text << "/* A general register's value; one that reads as a constant gives it. */\n"
         << "static inline TCGv_i32 gpr(int n)\n{\n";
    for (const auto& [number, value] : target.constants) {
        text << "    if (n == " << number << ") {\n        return "
             << (emulator.tlib() ? "gpr_constant_" + std::to_string(number) : emulator.constant(hex(value & mask(kWord))))
             << ";\n    }\n";
    }
    text << "    return cpu_gpr[n];\n}\n\n"
         << "/* A write to a general register; one that reads as a constant keeps it. */\n"
         << "static inline void gen_set_gpr(int n, TCGv_i32 value)\n{\n";
    for (const auto& [number, value] : target.constants) {
        text << "    if (n == " << number << ") {\n        return;\n    }\n";
    }
    text << "    tcg_gen_mov_i32(cpu_gpr[n], value);\n}\n\n";
    writeRegisterAccess(text, target, emulator);
    text << "/* An exception, raised with the state before the instruction. */\n"
         << "static inline void gen_raise(DisasContext *ctx, int exception)\n{\n";
    if (emulator.tlib()) {
        text << "    TCGv_i32 number = " << emulator.constant("exception") << ";\n\n";
    }
    text << "    tcg_gen_movi_i32(cpu_pc, ctx->pc);\n"
         << "    tcg_gen_movi_i32(cpu_delay, ctx->delay);\n"
         << "    gen_helper_raise(" << emulator.env << ", " << (emulator.tlib() ? "number" : emulator.constant("exception"))
         << ");\n";
    if (emulator.tlib()) {
        text << "    " << emulator.release("number") << "\n";
    }
    text << "}\n\n";
}

// A `previousPc` register (plan 0.3:E18.T63): at a block's end, the
// address of its last instruction, as QEMU's own OR1K keeps PPC.
std::string previousPc(const QemuTarget& target, const Emulator& emulator, int bytes) {
    std::string text;
    for (const TargetRegister& reg : target.registers) {
        const ptasm::SystemRegister* entry = systemRegisterOf(target, reg);
        if (entry == nullptr || std::ranges::find(entry->effects, "previousPc") == entry->effects.end()) {
            continue;
        }
        std::string const last = "base->pc_next - " + std::to_string(bytes);
        text += reg.named ? "    tcg_gen_movi_i32(cpu_reg_" + reg.ident + ", " + last + "); /* previousPc */\n"
                          : "    tcg_gen_st_i32(" + emulator.constant(last) + ", " + emulator.env + ", offsetof(CPUArchState, reg_" +
                                reg.ident + ")); /* previousPc */\n";
    }
    return text;
}

// The fetched instruction in `insn`, decoded. With two widths, its first
// halfword gives its length, `ctx->len`, and only a 32-bit instruction's
// second halfword is fetched.
std::string fetchAndDecode(const QemuTarget& target, const Emulator& emulator, const std::string& before,
                           Problems& problems) {
    std::string const refuse = "        gen_raise(ctx, " + exceptionMacro(target, "decode") +
                               ");\n        base->is_jmp = DISAS_NORETURN;\n    }\n";
    if (target.shortBits == 0) {
        return "    insn = " + emulator.fetch(target.insnBits, target.bigEndian) + ";\n" + before +
               "    if (!decode(ctx, insn)) {\n" + refuse;
    }
    if (target.longMask == 0) {
        problems.emplace_back("ptsim can't tell an instruction's length from its first halfword");
    }
    std::string const half = emulator.fetch(kHalfWord, target.bigEndian);
    std::string second = half;
    if (auto const found = second.find("ctx->pc"); found != std::string::npos) {
        second.insert(found + std::string("ctx->pc").size(), " + 2");
    }
    std::string const joined = target.bigEndian ? "(insn << 16) | " + second : "insn | ((uint32_t)" + second + " << 16)";
    return "    insn = " + half + ";\n    ctx->len = 2;\n    if ((insn & " + hex(target.longMask) + ") == " +
           hex(target.longMask) + ") {\n        insn = " + joined + ";\n        ctx->len = 4;\n    }\n" + before +
           "    if (!(ctx->len == 4 ? decode_insn32(ctx, insn) : decode_insn16(ctx, insn))) {\n" + refuse;
}

// The translator's loop: each instruction decoded and translated; a
// jump taken once its delay slot is done.
void writeLoop(std::ostringstream& text, const QemuTarget& target, const Emulator& emulator, Problems& problems) {
    bool const mixed = target.shortBits != 0;
    int const bytes = (mixed ? target.shortBits : target.insnBits) / kBitsPerByte;
    std::string const length = mixed ? std::string("ctx->len") : std::to_string(bytes);
    bool const interrupts = target.system && !target.system->interrupts.empty();
    if (target.insnBits != kHalfWord && target.insnBits != kWord) {
        problems.emplace_back("ptsim fetches 16- and 32-bit instructions only, not " + std::to_string(target.insnBits));
    }
    if (mixed && !previousPc(target, emulator, bytes).empty()) {
        problems.emplace_back("ptsim: a previousPc register with two instruction widths isn't written yet");
    }
    std::string const name = target.name;
    text << "static void " << name << "_tr_init_disas_context(DisasContextBase *base, CPUState *cs)\n{\n"
         << "    DisasContext *ctx = container_of(base, DisasContext, base);\n"
         << "    int bound = -(base->pc_first | TARGET_PAGE_MASK) / " << bytes << ";\n\n"
         << "    ctx->mem_idx = 0;\n"
         << "    ctx->delay = base->tb->flags;\n"
         << "    base->max_insns = MIN(base->max_insns, bound);\n}\n\n"
         << "static void " << name << "_tr_tb_start(DisasContextBase *base, CPUState *cs)\n{\n}\n\n"
         << "static void " << name << "_tr_insn_start(DisasContextBase *base, CPUState *cs)\n{\n"
         << "    DisasContext *ctx = container_of(base, DisasContext, base);\n\n"
         << "    tcg_gen_insn_start(base->pc_next, ctx->delay, 0);\n}\n\n"
         << "static void " << name << "_tr_translate_insn(DisasContextBase *base, CPUState *cs)\n{\n"
         << "    DisasContext *ctx = container_of(base, DisasContext, base);\n"
         << "    uint32_t insn;\n\n"
         << "    ctx->pc = base->pc_next;\n"
         << fetchAndDecode(target, emulator, "", problems)
         << "    base->pc_next += " << length << ";\n"
         << "    if (ctx->delay > 0 && --ctx->delay == 0 && base->is_jmp != DISAS_NORETURN) {\n"
         << "        base->is_jmp = DISAS_JUMP;\n    }\n"
         << (mixed ? "    /* stop before an instruction that might end on the next page */\n"
                     "    if (base->is_jmp == DISAS_NEXT &&\n"
                     "        base->pc_next - (base->pc_first & TARGET_PAGE_MASK) >= TARGET_PAGE_SIZE - 2) {\n"
                     "        base->is_jmp = DISAS_TOO_MANY;\n    }\n"
                   : "")
         << "}\n\n"
         << "static void " << name << "_tr_tb_stop(DisasContextBase *base, CPUState *cs)\n{\n"
         << "    DisasContext *ctx = container_of(base, DisasContext, base);\n\n"
         << "    if (base->is_jmp == DISAS_NORETURN) {\n        return;\n    }\n"
         << previousPc(target, emulator, bytes)
         << "    switch (base->is_jmp) {\n"
         << "    case DISAS_JUMP:\n        tcg_gen_mov_i32(cpu_pc, cpu_jmp_pc);\n        break;\n"
         << "    default:\n        tcg_gen_movi_i32(cpu_pc, base->pc_next);\n        break;\n    }\n"
         << "    tcg_gen_movi_i32(cpu_delay, ctx->delay);\n"
         << (interrupts
                 ? "    if (base->is_jmp == DISAS_UPDATE) {\n"
                   "        tcg_gen_exit_tb(NULL, 0); /* the state changed: an interrupt may now be taken */\n"
                   "        return;\n    }\n"
                 : "")
         << "    " << emulator.blockExit << "\n}\n\n"
         << "static const TranslatorOps " << name << "_tr_ops = {\n"
         << "    .init_disas_context = " << name << "_tr_init_disas_context,\n"
         << "    .tb_start = " << name << "_tr_tb_start,\n"
         << "    .insn_start = " << name << "_tr_insn_start,\n"
         << "    .translate_insn = " << name << "_tr_translate_insn,\n"
         << "    .tb_stop = " << name << "_tr_tb_stop,\n};\n\n"
         << "void " << name << "_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc,\n"
         << "    void *host_pc)\n{\n"
         << "    DisasContext ctx;\n\n"
         << "    translator_loop(cs, tb, max_insns, pc, host_pc, &" << name << "_tr_ops, &ctx.base, TCG_TYPE_VA);\n}\n";
}

// tlib's loop: it calls these for each block, one instruction at a time.
void writeTlibLoop(std::ostringstream& text, const QemuTarget& target, const Emulator& emulator, Problems& problems) {
    bool const mixed = target.shortBits != 0;
    int const bytes = (mixed ? target.shortBits : target.insnBits) / kBitsPerByte;
    std::string const length = mixed ? std::string("ctx->len") : std::to_string(bytes);
    if (target.insnBits != kHalfWord && target.insnBits != kWord) {
        problems.emplace_back("ptsim fetches 16- and 32-bit instructions only, not " + std::to_string(target.insnBits));
    }
    if (target.maxDelay > 0) {
        problems.emplace_back("ptsim renode: a delay slot isn't written yet (tlib's block needs the slot's state restored)");
    }
    if (!previousPc(target, emulator, bytes).empty()) {
        problems.emplace_back("ptsim renode: a previousPc register isn't written yet");
    }
    text << "/* The PC as the state holds it, before each instruction. */\n"
         << "void gen_sync_pc(DisasContext *ctx)\n{\n    tcg_gen_movi_i32(cpu_pc, ctx->base.pc);\n}\n\n"
         << "void setup_disas_context(DisasContextBase *base, CPUState *env)\n{\n"
         << "    DisasContext *ctx = (DisasContext *)base;\n\n"
         << "    base->mem_idx = 0;\n    ctx->mem_idx = 0;\n    ctx->delay = 0;\n}\n\n"
         << "int gen_breakpoint(DisasContextBase *base, CPUBreakpoint *bp)\n{\n"
         << "    DisasContext *ctx = (DisasContext *)base;\n\n"
         << "    tcg_gen_insn_start(base->pc);\n    ctx->pc = base->pc;\n    gen_raise(ctx, EXCP_DEBUG);\n"
         << "    base->pc += " << bytes << ";\n    base->is_jmp = DISAS_NORETURN;\n    return 1;\n}\n\n"
         << "int gen_intermediate_code(CPUState *env, DisasContextBase *base)\n{\n"
         << "    DisasContext *ctx = (DisasContext *)base;\n"
         << "    uint32_t insn;\n\n"
         << "    tcg_gen_insn_start(base->pc);\n"
         << "    ctx->pc = base->pc;\n    ctx->mem_idx = base->mem_idx;\n"
         << fetchAndDecode(target, emulator, "    gen_gpr_constants_new();\n", problems)
         << "    gen_gpr_constants_free();\n"
         << "    base->pc += " << length << ";\n    base->tb->size += " << length << ";\n"
         << "    if (ctx->delay > 0 && --ctx->delay == 0 && base->is_jmp != DISAS_NORETURN) {\n"
         << "        base->is_jmp = DISAS_JUMP;\n    }\n"
         << "    return (base->pc - (base->tb->pc & TARGET_PAGE_MASK)) < TARGET_PAGE_SIZE" << (mixed ? " - 2" : "") << ";\n}\n\n"
         << "uint32_t gen_intermediate_code_epilogue(CPUState *env, DisasContextBase *base)\n{\n"
         << "    switch (base->is_jmp) {\n"
         << "    case DISAS_NORETURN:\n        break;\n"
         << "    case DISAS_JUMP:\n        tcg_gen_mov_i32(cpu_pc, cpu_jmp_pc);\n"
         << "        gen_exit_tb_no_chaining(base->tb);\n        break;\n"
         << "    default: /* the next instruction, or the state changed: an interrupt may now be taken */\n"
         << "        tcg_gen_movi_i32(cpu_pc, base->pc);\n        gen_exit_tb_no_chaining(base->tb);\n        break;\n"
         << "    }\n    return 0;\n}\n\n"
         << "void restore_state_to_opc(CPUState *env, TranslationBlock *tb, target_ulong *data)\n{\n"
         << "    env->pc = data[0];\n    env->delay = 0;\n}\n";
}


} // namespace

std::string translateInstruction(const QemuTarget& target, const DecodedInstruction& decoded, Problems& problems,
                                 const Emulator& emulator) {
    return Instruction(target, decoded, problems, emulator).text();
}

std::string translateC(const QemuTarget& target, Problems& problems) {
    const Emulator& emulator = qemuNames();
    std::ostringstream text;
    text << "/*\n"
         << fileHeader(target, "The translator", " *") << " */\n\n"
         << "#include \"qemu/osdep.h\"\n"
         << "#include \"cpu.h\"\n"
         << "#include \"tcg/tcg-op.h\"\n"
         << "#include \"exec/translator.h\"\n"
         << "#include \"exec/translation-block.h\"\n"
         << "#include \"exec/target_page.h\"\n"
         << "#include \"exec/helper-proto.h\"\n"
         << "#include \"exec/helper-gen.h\"\n\n"
         << "#define HELPER_H \"helper.h\"\n"
         << "#include \"exec/helper-info.c.inc\"\n"
         << "#undef HELPER_H\n\n"
         << "#define DISAS_JUMP DISAS_TARGET_0   /* leave through jmp_pc */\n"
         << "#define DISAS_UPDATE DISAS_TARGET_1 /* leave after this instruction: the state changed */\n\n"
         << "typedef struct DisasContext {\n"
         << "    DisasContextBase base;\n"
         << "    uint32_t pc;    /* this instruction's address */\n"
         << "    int delay;      /* instructions until jmp_pc is taken; 0 for none */\n"
         << "    int mem_idx;\n"
         << (target.shortBits != 0 ? "    int len;        /* this instruction's bytes */\n" : "")
         << "} DisasContext;\n\n";
    for (int const shift : fieldShifts(target)) {
        text << "static int ex_shift_" << shift << "(DisasContext *ctx, int value)\n{\n    return value << " << shift
             << ";\n}\n\n";
    }
    if (target.shortBits != 0) {
        text << "#include \"decode-insns" << target.shortBits << ".c.inc\"\n";
    }
    text << "#include \"decode-insns.c.inc\"\n\n";
    writeState(text, target, emulator);
    for (const DecodedInstruction& decoded : target.instructions) {
        text << Instruction(target, decoded, problems, emulator).text() << '\n';
    }
    writeLoop(text, target, emulator, problems);
    return text.str();
}

std::string translateTlibC(const QemuTarget& target, Problems& problems) {
    const Emulator& emulator = tlibNames();
    std::ostringstream text;
    text << "/*\n"
         << fileHeader(target, "The translator", " *") << " */\n\n"
         << "#include \"bit_helper.h\"\n"
         << "#include \"cpu.h\"\n"
         << "#include \"tcg-op.h\"\n"
         << "#include \"tb-helper.h\"\n\n";
    for (int const shift : fieldShifts(target)) {
        text << "static int ex_shift_" << shift << "(DisasContext *ctx, int value)\n{\n    return value << " << shift
             << ";\n}\n\n";
    }
    if (target.shortBits != 0) {
        text << "#include \"decode-insns" << target.shortBits << ".c.inc\"\n";
    }
    text << "#include \"decode-insns.c.inc\"\n\n";
    writeState(text, target, emulator);
    for (const DecodedInstruction& decoded : target.instructions) {
        text << Instruction(target, decoded, problems, emulator).text() << '\n';
    }
    writeTlibLoop(text, target, emulator, problems);
    return text.str();
}

} // namespace ptsim
