// GAS's directives, by their dotted name (plan 0.2:E2.T1): what a
// compiler writes beyond ptasm's own directives.
#include "ptasm/assembler/AsmParser.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/SourceStatement.h"

#include <algorithm>
#include <any>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "generated/ptasmParser.h"
#include "ptasm/util/Text.h"

namespace {

using ptasm::lower;

bool isBindingDirective(const std::string& name) {
    return name == ".local" || name == ".weak";
}

} // namespace

std::vector<AsmParser::DirectiveArg> AsmParser::directiveArgs(ptasmParser::DirectiveArgsContext* ctx) {
    std::vector<DirectiveArg> args;
    if (ctx == nullptr) {
        return args;
    }
    for (ptasmParser::DirectiveArgContext* arg : ctx->directiveArg()) {
        DirectiveArg read;
        if (arg->STRING() != nullptr) {
            std::vector<std::uint8_t> const bytes = decodeStringLiteral(arg->STRING()->getText());
            read.kind = DirectiveArg::Kind::text;
            read.text.assign(bytes.begin(), bytes.end());
        } else if (arg->name() != nullptr) {
            read.kind = DirectiveArg::Kind::type;
            read.text = arg->name()->getText();
        } else if (arg->attReg() != nullptr) {
            read.kind = DirectiveArg::Kind::reg;
            read.text = arg->attReg()->getText().substr(1);
        } else {
            read.terms = std::any_cast<Operand>(visit(arg->expression())).terms;
        }
        args.push_back(std::move(read));
    }
    return args;
}

void AsmParser::handleDotted(ptasmParser::DottedDirectiveContext* ctx) {
    std::string const name = lower(ctx->SECTION_NAME()->getText());
    size_t const line = ctx->getStart()->getLine();
    std::vector<DirectiveArg> const args = directiveArgs(ctx->directiveArgs());
    if (!runGasDirective(name, args, line)) {
        diagnostics->error(line, "unknown directive '" + ctx->SECTION_NAME()->getText() + "'");
    }
}

// The elf.flags entry a directive sets (plan 0.2:E4.A11), if any.
std::optional<std::string> AsmParser::elfFlagFor(const std::string& name) const {
    if (elfFlags == nullptr) {
        return std::nullopt;
    }
    for (const auto& [flag, entry] : *elfFlags) {
        if (lower(entry.directive) == name) {
            return flag;
        }
    }
    return std::nullopt;
}

// False for a directive ptasm doesn't know.
bool AsmParser::runGasDirective(const std::string& name, const std::vector<DirectiveArg>& args, size_t line) {
    if (name == ".p2align" || name == ".balign") {
        gasAlign(name, args, line);
    } else if (name == ".dword" && dwordSlotBytes > 0) {
        gasDword(args, line);
    } else if (name == ".type") {
        gasType(args, line);
    } else if (name == ".size") {
        gasSize(args, line);
    } else if (isBindingDirective(name)) {
        gasBinding(name, args, line);
    } else if (name == ".comm") {
        gasCommon(args, line);
    } else if (name == ".file" || name == ".ident") {
        gasFileOrIdent(name, args, line);
    } else if (name == ".intel_syntax" || name == ".att_syntax") {
        gasSyntax(name, args, line);
    } else if (name.starts_with(".cfi_")) {
        gasCfi(name, args, line);
    } else if (name == ".attribute") {
        gasAttribute(args, line);
    } else if (name == ".option") {
        gasOption(args, line);
    } else if (name == ".include") {
        // Its file's lines follow it already (plan 0.2:E2.A7, expandIncludes).
        if (args.size() != 1 || args.front().kind != DirectiveArg::Kind::text) {
            diagnostics->error(line, ".include takes one string, the file's name");
        }
    } else if (std::optional<std::string> const flag = elfFlagFor(name)) {
        if (!args.empty()) {
            diagnostics->error(line, name + " takes nothing: it sets the ELF header's " + *flag);
        } else {
            statements.emplace_back(directive::ElfFlag{.line = line, .name = *flag});
        }
    } else if (name != ".addrsig" && name != ".addrsig_sym") {
        // .addrsig only feeds a linker's identical-code folding.
        return false;
    }
    return true;
}

std::optional<std::string> AsmParser::argName(const DirectiveArg& arg, size_t line, const char* what) {
    if (arg.kind == DirectiveArg::Kind::value && arg.terms.size() == 1 && !arg.terms.front().label.empty() &&
        !arg.terms.front().negated) {
        std::string const& name = arg.terms.front().label;
        if (registerNamed(name)) {
            diagnostics->error(line, "'" + name + "' is a register; it can't be " + what);
            return std::nullopt;
        }
        return name;
    }
    diagnostics->error(line, std::string("expected a name: ") + what);
    return std::nullopt;
}

// .p2align log2[, fill[, max]] and .balign bytes[, fill[, max]].
// .dword expr, ...: RISC-V's GNU as and llvm-mc name for 8-byte data
// (plan 0.2:E3.A12), for a machine file that gives its width.
void AsmParser::gasDword(const std::vector<DirectiveArg>& args, size_t line) {
    std::vector<Operand> items;
    for (const DirectiveArg& arg : args) {
        if (arg.kind != DirectiveArg::Kind::value) {
            diagnostics->error(line, ".dword takes expressions");
            return;
        }
        Operand item;
        item.type = ArgType::immediate;
        item.terms = arg.terms;
        rejectRegisters(item.terms, line);
        items.push_back(std::move(item));
    }
    if (items.empty()) {
        diagnostics->error(line, ".dword takes expressions");
        return;
    }
    addDataSlots(dwordSlotBytes, false, items, line);
}

void AsmParser::gasAlign(const std::string& name, const std::vector<DirectiveArg>& args, size_t line) {
    constexpr size_t kMostArgs = 3;
    bool const valued = std::ranges::all_of(args, [](const DirectiveArg& arg) {
        return arg.kind == DirectiveArg::Kind::value;
    });
    if (args.empty() || args.size() > kMostArgs || !valued) {
        diagnostics->error(line, name + " takes an alignment, then a fill byte and a most to pad, both optional");
        return;
    }
    directive::Align align{.line = line, .terms = args[0].terms, .power = name == ".p2align"};
    if (args.size() > 1) {
        align.fill = args[1].terms;
    }
    if (args.size() > 2) {
        align.most = args[2].terms;
    }
    for (std::vector<Term>* terms : {&align.terms, &align.fill, &align.most}) {
        rejectRegisters(*terms, line);
    }
    statements.emplace_back(std::move(align));
}

// .type name, @function: the ELF symbol type (also %function or
// "function", as GAS takes them).
void AsmParser::gasType(const std::vector<DirectiveArg>& args, size_t line) {
    if (args.size() != 2 || args[1].kind == DirectiveArg::Kind::value) {
        diagnostics->error(line, ".type takes a name and a type: .type main, @function");
        return;
    }
    std::optional<std::string> const name = argName(args[0], line, "the symbol .type sets");
    std::string const type = lower(args[1].text);
    if (type != "function" && type != "object" && type != "notype") {
        diagnostics->error(line, "'" + args[1].text + "' isn't a symbol type ptasm writes: @function, @object or "
                                 "@notype");
        return;
    }
    if (name) {
        statements.emplace_back(directive::SymbolType{.line = line, .name = *name, .type = type});
    }
}

// .size name, expr: evaluated once the layout is known.
void AsmParser::gasSize(const std::vector<DirectiveArg>& args, size_t line) {
    if (args.size() != 2 || args[1].kind != DirectiveArg::Kind::value) {
        diagnostics->error(line, ".size takes a name and a size: .size main, .Lfunc_end0 - main");
        return;
    }
    std::optional<std::string> const name = argName(args[0], line, "the symbol .size sets");
    std::vector<Term> terms = args[1].terms;
    rejectRegisters(terms, line);
    if (name) {
        statements.emplace_back(directive::SymbolSize{.line = line, .name = *name, .terms = std::move(terms)});
    }
}

// .local name, ... and .weak name, ...
void AsmParser::gasBinding(const std::string& directiveName, const std::vector<DirectiveArg>& args, size_t line) {
    bool const weak = directiveName == ".weak";
    if (args.empty()) {
        diagnostics->error(line, directiveName + " takes one or more names");
    }
    for (const DirectiveArg& arg : args) {
        if (std::optional<std::string> const name = argName(arg, line, weak ? "made weak" : "made local")) {
            if (weak) {
                statements.emplace_back(directive::Weak{.line = line, .name = *name});
            } else {
                statements.emplace_back(directive::Local{.line = line, .name = *name});
            }
        }
    }
}

// .comm name, size[, align].
void AsmParser::gasCommon(const std::vector<DirectiveArg>& args, size_t line) {
    bool const valued = std::ranges::all_of(args, [](const DirectiveArg& arg) {
        return arg.kind == DirectiveArg::Kind::value;
    });
    if (args.size() < 2 || args.size() > 3 || !valued) {
        diagnostics->error(line, ".comm takes a name, a size and an alignment (optional): .comm buffer, 64, 8");
        return;
    }
    std::optional<std::string> const name = argName(args[0], line, "a common symbol");
    directive::Common common{.line = line, .name = name.value_or(""), .size = args[1].terms, .align = {}};
    if (args.size() == 3) {
        common.align = args[2].terms;
    }
    rejectRegisters(common.size, line);
    rejectRegisters(common.align, line);
    if (name) {
        statements.emplace_back(std::move(common));
    }
}

// .file "name" (not DWARF's .file 1 "name") and .ident "text".
void AsmParser::gasFileOrIdent(const std::string& name, const std::vector<DirectiveArg>& args, size_t line) {
    if (args.size() != 1 || args[0].kind != DirectiveArg::Kind::text) {
        diagnostics->error(line, name == ".file" ? ".file takes one string, the source file's name (a numbered "
                                                   ".file, for DWARF, isn't supported yet)"
                                                 : ".ident takes one string");
        return;
    }
    if (name == ".file") {
        statements.emplace_back(directive::File{.name = args[0].text});
    } else {
        statements.emplace_back(directive::Ident{.text = args[0].text});
    }
}

// .intel_syntax noprefix and .att_syntax: the file must already be read
// in that syntax, chosen before parsing (the machine file, -s).
void AsmParser::gasSyntax(const std::string& name, const std::vector<DirectiveArg>& args, size_t line) {
    bool const intel = name == ".intel_syntax";
    if (intel && (args.size() != 1 || lower(argName(args[0], line, "noprefix").value_or("")) != "noprefix")) {
        diagnostics->error(line, ".intel_syntax is read only as .intel_syntax noprefix (registers without %)");
        return;
    }
    if (intel == att) {
        diagnostics->error(line, std::string(name) + " in a file read as " + (att ? "AT&T" : "Intel") +
                                     "; the syntax is chosen before reading (-s, or the machine file)");
    }
}

// .section name, "flags", @type, entsize.
void AsmParser::sectionAttributes(ptasmParser::DirectiveArgsContext* ctx, directive::Section& section) {
    std::vector<DirectiveArg> const args = directiveArgs(ctx);
    constexpr size_t kMostArgs = 3;
    if (args.empty() || args.size() > kMostArgs || args[0].kind != DirectiveArg::Kind::text ||
        (args.size() > 1 && args[1].kind == DirectiveArg::Kind::value) ||
        (args.size() > 2 && args[2].kind != DirectiveArg::Kind::value)) {
        diagnostics->error(section.line, R"(.section takes a name, then "flags", @type and an entry size: )"
                                         R"(.section .rodata.str1.1, "aMS", @progbits, 1)");
        return;
    }
    section.flags = args[0].text;
    if (size_t const unknown = args[0].text.find_first_not_of("awxMST"); unknown != std::string::npos) {
        diagnostics->error(section.line, "section flag '" + args[0].text.substr(unknown, 1) +
                                             "' isn't supported; ptasm knows a (alloc), w (write), x (code), "
                                             "M (merge), S (strings) and T (thread-local)");
    }
    if (args.size() > 1) {
        section.type = lower(args[1].text);
        if (section.type != "progbits" && section.type != "nobits" && section.type != "note") {
            diagnostics->error(section.line, "section type '@" + args[1].text +
                                                 "' isn't supported; ptasm knows @progbits, @nobits and @note");
        }
    }
    if (args.size() > 2) {
        section.entsize = args[2].terms;
        rejectRegisters(section.entsize, section.line);
    }
}

// .cfi_* (plan 0.2:E4.T3): the ones GCC and clang write, each with its
// register and value, as GNU as and llvm-mc take them.
void AsmParser::gasCfi(const std::string& name, const std::vector<DirectiveArg>& args, size_t line) {
    struct Shape {
        bool reg = false;
        bool value = false;
    };
    static const std::map<std::string, Shape> kShapes = {
        {"startproc", {}},
        {"endproc", {}},
        {"def_cfa", {.reg = true, .value = true}},
        {"def_cfa_offset", {.value = true}},
        {"def_cfa_register", {.reg = true}},
        {"offset", {.reg = true, .value = true}},
        {"restore", {.reg = true}},
        {"remember_state", {}},
        {"restore_state", {}},
    };
    std::string const directive = name.substr(std::string(".cfi_").size());
    if (directive == "sections") {
        gasCfiSections(args, line);
        return;
    }
    auto const shape = kShapes.find(directive);
    if (shape == kShapes.end()) {
        diagnostics->error(line, "'" + name + "' isn't one ptasm writes: only the .cfi_* directives compilers write "
                                 "(startproc, endproc, def_cfa, def_cfa_offset, def_cfa_register, offset, restore, "
                                 "remember_state, restore_state, sections)");
        return;
    }
    size_t const wanted = (shape->second.reg ? 1 : 0) + (shape->second.value ? 1 : 0);
    bool const valued = !shape->second.value || (args.size() == wanted && args.back().kind == DirectiveArg::Kind::value);
    if (args.size() != wanted || !valued) {
        static const std::map<std::pair<bool, bool>, std::string> kTakes = {
            {{true, true}, "a register and an offset"}, {{true, false}, "a register"},
            {{false, true}, "an offset"},               {{false, false}, "nothing"}};
        std::string const& takes = kTakes.at({shape->second.reg, shape->second.value});
        diagnostics->error(line, name + " takes " + takes);
        return;
    }
    directive::Cfi cfi{.line = line, .op = directive};
    if (shape->second.reg && !cfiRegister(args.front(), line, cfi)) {
        return;
    }
    if (shape->second.value) {
        cfi.value = args.back().terms;
        rejectRegisters(cfi.value, line);
    }
    statements.emplace_back(std::move(cfi));
}

// .cfi_sections .eh_frame, .debug_frame: either or both.
void AsmParser::gasCfiSections(const std::vector<DirectiveArg>& args, size_t line) {
    directive::Cfi cfi{.line = line, .op = "sections"};
    for (const DirectiveArg& arg : args) {
        std::string const section =
            arg.kind == DirectiveArg::Kind::value && arg.terms.size() == 1 ? lower(arg.terms.front().label) : "";
        if (section == ".eh_frame") {
            cfi.ehFrame = true;
        } else if (section == ".debug_frame") {
            cfi.debugFrame = true;
        } else {
            diagnostics->error(line, ".cfi_sections takes .eh_frame, .debug_frame or both");
            return;
        }
    }
    if (args.empty()) {
        diagnostics->error(line, ".cfi_sections takes .eh_frame, .debug_frame or both");
        return;
    }
    statements.emplace_back(std::move(cfi));
}

bool AsmParser::cfiRegister(const DirectiveArg& arg, size_t line, directive::Cfi& cfi) {
    std::string name;
    if (arg.kind == DirectiveArg::Kind::reg) {
        name = arg.text;
    } else if (arg.kind == DirectiveArg::Kind::value && arg.terms.size() == 1 && !arg.terms.front().negated) {
        if (arg.terms.front().label.empty()) {
            cfi.reg = static_cast<int>(arg.terms.front().value); // a DWARF number, as written
            if (*cfi.reg < 0 || arg.terms.front().value != *cfi.reg) {
                diagnostics->error(line, "a DWARF register number is 0 or more");
                return false;
            }
            return true;
        }
        name = arg.terms.front().label;
    }
    if (name.empty() || !registerNamed(name)) {
        diagnostics->error(line, "expected a register" + (name.empty() ? std::string() : ": '" + name + "' isn't one"));
        return false;
    }
    cfi.registerName = name;
    return true;
}

// .attribute arch, "rv32i2p1" and .attribute stack_align, 16: a tag by
// name (or number) and a string or a number (plan 0.2:E2.T2).
void AsmParser::gasAttribute(const std::vector<DirectiveArg>& args, size_t line) {
    if (args.size() != 2 || args[0].kind != DirectiveArg::Kind::value || args[0].terms.size() != 1) {
        diagnostics->error(line, ".attribute takes a tag and a value: .attribute stack_align, 16");
        return;
    }
    directive::Attribute attribute{.line = line, .tag = args[0].terms.front().label};
    if (attribute.tag.empty()) {
        attribute.number = static_cast<int>(args[0].terms.front().value);
    }
    if (args[1].kind == DirectiveArg::Kind::text) {
        attribute.text = args[1].text;
    } else if (args[1].kind == DirectiveArg::Kind::value) {
        attribute.value = args[1].terms;
        rejectRegisters(attribute.value, line);
    } else {
        diagnostics->error(line, ".attribute's value is a number or a string");
        return;
    }
    statements.emplace_back(std::move(attribute));
}

// .option pic and .option nopic set what a pseudo-instruction's isPic()
// tests from that line on (plan 0.2:E2.A5); .option push and .option pop
// save and restore that state (plan 0.3:E7.A2); .option norelax is what
// ptasm does anyway (it asks for no linker relaxation). The others GNU as
// takes aren't read.
void AsmParser::gasOption(const std::vector<DirectiveArg>& args, size_t line) {
    std::string const option =
        args.size() == 1 && args[0].kind == DirectiveArg::Kind::value && args[0].terms.size() == 1
            ? lower(args[0].terms.front().label)
            : "";
    if (option == "pic" || option == "nopic") {
        statements.emplace_back(directive::Pic{.line = line, .on = option == "pic"});
    } else if (option == "push" || option == "pop") {
        statements.emplace_back(directive::OptionStack{.line = line, .push = option == "push"});
    } else if (option == "rvc" || option == "norvc") {
        statements.emplace_back(directive::Compression{.line = line, .on = option == "rvc"});
    } else if (option != "norelax") {
        diagnostics->error(line, ".option is read as .option pic, nopic, rvc, norvc, norelax, push or pop only");
    }
}

