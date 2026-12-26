#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "ptasm/assembler/Bom.h"

// What AsmParser makes of the source: one entry per line, in file order,
// for the Assembler to run. A line that becomes bytes (an instruction,
// data, padding) is a Statement; a label and each directive is its own kind, its
// expressions left unevaluated, since a directive's effect depends on
// what came before it.
// A formula (plan 0.2:E2.A1): a value computed with GNU as's operators,
// worked out once its names are known. A leaf is a name, or a number
// when `name` is empty; otherwise `op` ("*", "<<", "==", or "u-", "u~",
// "u!" for the unary ones) applies to `operands`.
// NOLINTNEXTLINE(misc-no-recursion): a formula's operands are formulas.
struct Formula {
    std::string op;
    std::string name;
    int64_t value{};
    std::vector<Formula> operands;
};

namespace directive {

struct Label { // name: -- the current address
    size_t line{};
    std::string name;
};
struct Org { // .ORG expr: a new absolute section at that address
    size_t line{};
    std::vector<Term> terms;
};
struct Equ { // name .EQU expr: a constant, not redefinable
    size_t line{};
    std::string name;
    std::vector<Term> terms;
    std::shared_ptr<const Formula> formula; // a formula's constant: its value, in place of `terms`
};
struct Set { // .SET name, expr: a constant, redefinable
    size_t line{};
    std::string name;
    std::vector<Term> terms;
};
struct Global { // .GLOBAL name
    std::string name;
};
struct Extern { // .EXTERN name
    std::string name;
};
struct Section { // .SECTION name[, "flags"[, @type[, entsize]]], .TEXT, .DATA, .BSS
    size_t line{};
    std::string name;
    // As GAS's .section gives them (plan 0.2:E2.T1); none when only named.
    std::optional<std::string> flags;
    std::string type;          // "progbits", "nobits", "note"; empty for the name's own
    std::vector<Term> entsize; // a mergeable section's entry size
};
struct Align { // .ALIGN expr, .P2ALIGN log2[, fill[, max]]: padding to a multiple
    size_t line{};
    std::vector<Term> terms;
    bool power = false;      // .P2ALIGN: the multiple is 2 to the power of terms
    std::vector<Term> fill;  // the padding byte; empty: zeros (NOPs in code, later)
    std::vector<Term> most;  // pad only if it takes at most this many bytes
};
struct SymbolType { // .TYPE name, @function|@object|@notype
    size_t line{};
    std::string name;
    std::string type;
};
struct SymbolSize { // .SIZE name, expr: evaluated after layout
    size_t line{};
    std::string name;
    std::vector<Term> terms;
};
struct Local { // .LOCAL name
    size_t line{};
    std::string name;
};
struct Weak { // .weak name: global, bound STB_WEAK
    size_t line{};
    std::string name;
};
struct Common { // .COMM name, size[, align]: in .bss when .LOCAL, else a common symbol
    size_t line{};
    std::string name;
    std::vector<Term> size;
    std::vector<Term> align;
};
struct File { // .FILE "name"
    std::string name;
};
struct Ident { // .IDENT "text": a line of .comment
    std::string text;
};
struct ElfFlag { // a machine file's e_flags directive, OR1K's .nodelay (plan 0.2:E4.A11)
    size_t line{};
    std::string name; // the elf.flags entry it sets
};
struct Pic { // .option pic / .option nopic: what isPic() tests from here on (plan 0.2:E2.A5)
    size_t line{};
    bool on = false;
};
struct Compression { // .option rvc / .option norvc (plan 0.3:E20.T106)
    size_t line{};
    bool on = false;
};
struct OptionStack { // .option push / .option pop: Pic's and Compression's state saved or restored (plan 0.3:E7.A2)
    size_t line{};
    bool push = false;
};
struct Attribute { // .attribute tag, value: a build attribute (plan 0.2:E2.T2)
    size_t line{};
    std::string tag;           // its name, or empty with a number
    int number{};
    std::vector<Term> value;   // a number's terms
    std::optional<std::string> text; // or a string
};
struct Space { // .SPACE expr[, fill]: that many reserved zero bytes, or fill bytes
    size_t line{};
    std::vector<Term> terms;
    std::vector<Term> fill; // empty: zeros
};
// .cfi_* (plan 0.2:E4.T3): `op` the directive's name after ".cfi_";
// its register, and `value` its offset.
// .cfi_sections sets `ehFrame` and `debugFrame`.
struct Cfi {
    size_t line{};
    std::string op;
    std::optional<int> reg;   // written as a number
    std::string registerName; // or as a name, its number the machine file's
    std::vector<Term> value;
    bool ehFrame = false;
    bool debugFrame = false;
};
// -v only: a line of the trace, printed when the Assembler reaches it, so
// the parser's echo of each line stays next to what assembling it prints.
struct Trace {
    std::string text;
};

} // namespace directive

using SourceStatement = std::variant<Statement, directive::Label, directive::Org, directive::Equ, directive::Set, directive::Global,
                                     directive::Extern, directive::Section, directive::Align, directive::Space,
                                     directive::Trace, directive::SymbolType, directive::SymbolSize,
                                     directive::Local, directive::Weak, directive::Common, directive::File, directive::Ident,
                                     directive::Cfi, directive::Attribute, directive::ElfFlag,
                                     directive::Pic, directive::OptionStack,
                                     directive::Compression>;
