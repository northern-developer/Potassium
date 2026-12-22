grammar ptasm;

/* ANTLR4 ver 4.10 or newer required */
options {
    caseInsensitive = true;
}

// Two top-level entry rules, not one -- ROADMAP.md's Ticket 4 "whole-file
// grammar dispatch mechanism": which one gets called is decided once per
// run, before parsing starts (by the resolved machine file's declared syntax),
// not per line. `intelLine`/`attLine` both reference the *same*
// `directive`/`dataDirective`/`label` rules, unchanged -- those are
// already shared between conventions; only `instruction` (the mnemonic +
// operand-list shape) actually differs, so only it gets an AT&T-specific
// sibling (`attInstruction`, below).
intelProg
    : intelLine* intelLastLine? EOF
    ;

attProg
    : attLine* attLastLine? EOF
    ;

// A line may start with whitespace, labelled or not: the `:` is what
// marks a label, so `  y: AAA` is label `y` then instruction `AAA`.
intelLine
    : (
        instruction
        | WS? directive
        | (WS? label)? WS? dataDirective
        | WS? label
    )? WS? COMMENT? EOL
    ;

attLine
    : (
        attInstruction
        | WS? directive
        | (WS? label)? WS? dataDirective
        | WS? label
    )? WS? COMMENT? EOL
    ;

// The file's last line, which need not end with a newline. Never empty,
// so the loop above and this rule cannot both claim the same input.
intelLastLine
    : (
        instruction
        | WS? directive
        | (WS? label)? WS? dataDirective
        | WS? label
    ) WS? COMMENT?
    | WS? COMMENT
    | WS
    ;

attLastLine
    : (
        attInstruction
        | WS? directive
        | (WS? label)? WS? dataDirective
        | WS? label
    ) WS? COMMENT?
    | WS? COMMENT
    | WS
    ;

instruction
    : (WS? label)? WS? mnemonic WS? operandList
    ;

attInstruction
    : (WS? label)? WS? mnemonic WS? attOperandList
    ;

// GAS's spelling too: .equ name, expr and .set name, expr.
directive
    : name WS EQU WS expression
    | name WS SET WS expression
    | EQU WS name WS? ',' WS? expression
    | SET WS name WS? ',' WS? expression
    | ORG WS expression
    | GLOBAL WS name
    | ALIGN WS expression
    | EXTERN WS name
    | SECTION WS sectionName (WS? ',' WS? directiveArgs)?
    | TEXT
    | DATA
    | BSS
    | dottedDirective
    ;

// A section name may be dotted (.data), plain (data) or quoted
// (".note.GNU-stack"), as GAS writes it.
// GCC's names include ptasm's keywords (.section .text) and '-'
// (.note.GNU-stack), written without spaces.
sectionName
    : sectionWord ('-' sectionWord)*
    | STRING
    ;

sectionWord
    : name
    | TEXT
    | DATA
    | BSS
    | NUMBER
    ;

// Any other directive, by its dotted name: GAS's .type, .size, .p2align,
// .file, .ident, .cfi_*, ... (plan 0.2:E2.T1). Its arguments are read
// generically; AsmParser knows which directives there are, and what each
// takes, so an unknown one gets a message naming it.
dottedDirective
    : SECTION_NAME (WS directiveArgs)?
    ;

directiveArgs
    : directiveArg (WS? ',' WS? directiveArg)*
    ;

// "aMS", @progbits, %rbx (a register, as .cfi_offset names one), or an
// expression (a number, a name, .Lfunc_end0 - main).
directiveArg
    : STRING
    | '@' name
    | attReg
    | expression
    ;


// 1: -- a numbered label, as GNU as writes it (plan 0.2:E3.T1): defined
// any number of times, named by the nearest one before (1b) or after (1f).
label
    : name ':'
    | NUMBER ':'
    ;

operandList
    : (operand WS? ( ',' WS? operand )*)?
    ;

// A register is a name (E1.T1): R<n>, PC, or a name in the machine
// file's register list. The grammar can't tell a register from a label,
// so an operand is a value, or a bracketed address with its terms in any
// order; AsmParser sets its mode from which terms are registers.
operand
    : baseMemory
    | value
    | memory
    | memoryIndirect
    ;

// GNU as's base-and-displacement shape (plan 0.2:E2.T2): 8(sp),
// %lo(x)(a0), lo(x)(r3), (sp) -- [base + displacement]. Only a register
// inside makes it one; AsmParser reads lo(x) and (x) as before.
baseMemory
    : value? WS? '(' WS? (registerTerm | name) WS? ')'
    ;

// Intel's width word before a memory operand: dword ptr [rbp - 4]
// (plan 0.2:E1.T2); the machine file says which words there are.
memory
    : (name WS PTR WS?)? '[' WS? address WS? ']'
    ;

memoryIndirect
    : '[' WS? '[' WS? address WS? ']' WS? ']'
    ;

// [BX + 4], [4 + BX], [msg + BX], [R10 + %lo(msg)]: each term with the
// sign before it.
address
    : addressTerm (WS? ('+' | '-') WS? addressTerm)*
    ;

// An index register with its scale, either way round: [rdi + 4*rcx],
// [rdi + rcx*4] (plan 0.2:E1.T2).
// Inside brackets a part after the symbol takes the one name before it:
// [rip + sym@GOTPCREL].
addressTerm
    : '-'? WS? (addressPart | nameSuffix | scaledTerm | registerTerm | addressFormula)
    ;

// A name, a number, or a formula above + and - (plan 0.2:E2.A1):
// [rbp - 2*4], [rbp + (1+2)*4]; inside parentheses, any expression.
addressFormula
    : '(' WS? expression WS? ')'
    | ('~' | '!') WS? addressFormula
    | addressFormula WS? ('*' | '/' | '%' | '<<' | '>>') WS? addressFormula
    | addressFormula WS? ('|' | '&' | '^' | '!') WS? addressFormula
    | name
    | number
    ;

nameSuffix
    : name WS? '@' WS? name
    ;

scaledTerm
    : (registerTerm | name) WS? '*' WS? number
    | number WS? '*' WS? (registerTerm | name)
    ;

// An operand's number, or one part of an address written PART(expr):
// %hi(msg) and %lo(msg) (RISC-V), hi(msg), ha(msg) and lo(msg) (OR1K).
// Which parts exist is up to the machine file's forms.
// sym@PLT, sym@GOTPCREL: an address part written after the symbol
// (plan 0.2:E2.T1, decision 6), kept as "@plt"; which exist is up to the
// machine file's forms, as for %hi.
value
    : addressPart
    | suffixPart
    | expression
    ;

suffixPart
    : expression WS? '@' WS? name
    ;

addressPart
    : '%'? name WS? '(' WS? expression WS? ')'
    ;

// R<n> and PC are always registers; a list name is a `name`, told apart
// in AsmParser.
registerTerm
    : REG
    | PC
    ;

// A sum of names and numbers; the first may be negated (`-16`, `-msg + 4`).
// A register here is a register operand when it stands alone, and an
// error anywhere else (registers aren't values).
// GNU as's expressions (plan 0.2:E2.A1), its levels highest first:
// the unary operators, then * / % << >>, then | & ^ ! (or not), then +
// - and the comparisons, then && ||; each level left to right. A sum of
// names and numbers is the operand's terms; any other part is a formula
// (AsmParser).
expression
    : '(' WS? expression WS? ')'
    | ('-' | '+' | '~' | '!') WS? expression
    | expression WS? ('*' | '/' | '%' | '<<' | '>>') WS? expression
    | expression WS? ('|' | '&' | '^' | '!') WS? expression
    | expression WS? ('+' | '-' | '==' | '!=' | '<>' | '<=' | '>=' | '<' | '>') WS? expression
    | expression WS? ('&&' | '||') WS? expression
    | name
    | number
    | registerTerm
    | '.'
    | LABEL_REF
    ;

// AT&T addressing modes (ROADMAP.md's Ticket 4 "addressing-mode
// decidability" section) -- a separate rule set from Intel's own above,
// not a shared one: every real shape here has its own unambiguous
// leading token (`%`/`$`/`(`/a bare `expression`), so no grammar-level
// ambiguity between alternatives, but the two conventions' *shapes*
// (bracket-with-plus vs. displacement-before-parens, for one) are
// genuinely different, not just re-spelled -- see the GAS-vs-MASM
// addressing-mode reference table in ROADMAP.md. `REG` itself is a
// shared leaf, unchanged from Intel's own `register`/`registerIndirect`
// above -- only the sigil/bracket shape wrapping it differs.
attOperandList
    : (attOperand WS? ( ',' WS? attOperand )*)?
    ;

attOperand
    : attRegister
    | attImmediate
    | attIndirectTarget
    | attScaledIndex
    | attIndexed
    | attRegisterIndirect
    | value
    ;

// A displacement may lead with a minus, as any expression may: `-4(%R5)`.
attDisplacement
    : value
    ;

// %R5, %PC, or %name from the register list (E1.T1 decision 7).
attReg
    : '%' (REG | PC | NAME)
    ;

attRegister
    : attReg
    ;

attRegisterIndirect
    : '(' WS? attReg WS? ')'
    ;

attImmediate
    : '$' value
    ;

// `disp(%reg)`; with the program counter (`disp(%rip)`), PC-relative,
// Intel's `[RIP + disp]`.
attIndexed
    : attDisplacement WS? '(' WS? attReg WS? ')'
    ;

// `disp(base, index, scale)` -- the one real mode with no single ptasm
// ArgType to map onto (see the decidability section's own resolution):
// the Visitor needs to turn one match of this rule into *two* ArgData
// entries (base in one operand slot, index-plus-scale in another),
// not implemented yet -- this is the grammar shape alone, matching the
// real AT&T form exactly (displacement, base register, index register,
// and a constant scale, in that order).
// The displacement and the scale may be left out, as GAS allows:
// (%rdi,%rcx,4), (%rdi,%rcx) (plan 0.2:E1.T2).
attScaledIndex
    : attDisplacement? WS? '(' WS? attReg WS? ',' WS? attReg WS? (',' WS? number WS?)? ')'
    ;

// `*%reg`: AT&T's explicit indirect jump/call target marker -- not its
// own ArgType, resolves to the same `regindex` meaning as a bare
// `(%reg)` (see the reference table) once the Visitor-side mapping for
// it exists.
// `*%reg` (the register's value) and `*mem` (a jump through memory), as
// GAS reads them.
attIndirectTarget
    : '*' WS? (attScaledIndex | attIndexed | attRegisterIndirect | attReg)
    ;

string_
    : STRING
    ;

// A dotted name (.LBB0_2, .L.str.1) is a name too; a line starting with
// one is a label when a ':' follows it, else a directive.
name
    : NAME
    | SECTION_NAME
    ;

number
    : HEX
    | BYTE
    | NUMBER
    ;

mnemonic
    : NAME
    ;
    
dataDirective
    : DATA_BYTE WS expressionList
    | DATA_STRING WS STRING
    | DATA_STRINGZ WS STRING
    | DATA_WORD WS expressionList
    | DATA_SHORT WS expressionList
    | DATA_LONG WS expressionList
    | DATA_QUAD WS expressionList
    | DATA_ADDR WS expressionList
    | SPACE WS expression (WS? ',' WS? expression)? // .space size, fill (plan 0.2:E2.A9)
    ;

// .WORD/.LONG/.INT/.QUAD/.ADDR's items: expressions, labels included
// (Ticket 20), each resolved like an instruction operand.
expressionList
    : expression ( WS? ',' WS? expression )*
    ;

ORG
    : '.ORG'
    ;

EQU
    : '.EQU'
    ;

// Like EQU, but may be redefined; a use sees the value set before it.
SET
    : '.SET'
    ;

GLOBAL
    : '.GLOBAL'
    | '.GLOBL'
    ;

ALIGN
    : '.ALIGN'
    ;

// Recorded via CodeGen::markExtern/isExtern (mirroring .GLOBAL's own
// markGlobal/isGlobal) -- purely a record for now, same as .GLOBAL was
// before the ELF writer existed to consult it. Not yet wired into any
// "referenced but never defined" error, since that mechanism doesn't
// exist yet either (see ROADMAP.md Ticket 4's deferred name-lookup note).
EXTERN
    : '.EXTERN'
    ;

// Starts a new, explicitly-named Block -- or, if the current block is
// still empty, just names it in place rather than leaving an empty block
// behind. See CodeGen::openSection.
SECTION
    : '.SECTION'
    ;

// Shorthands for .SECTION .text / .data / .bss.
TEXT
    : '.TEXT'
    ;

DATA
    : '.DATA'
    ;

BSS
    : '.BSS'
    ;

// Reserves n zero bytes (no file bytes in a .bss section).
SPACE
    : '.SPACE'
    | '.ZERO'
    ;

// Intel's `dword ptr`: a keyword, as it is in GAS's Intel syntax.
PTR
    : 'PTR'
    ;

// The program counter on every CPU (E1.T1 decision 17). Other spellings
// of it (AMD64's RIP) are entries in the machine file's register list,
// with the pc role.
PC
    : 'PC'
    ;


DATA_BYTE
    : '.BYTE'
    ;

DATA_STRING
    : '.ASCII'
    ;

// Like DATA_STRING (.ASCII), but Visitor::visitDataline appends a
// trailing NUL -- the one difference between the two, per Ticket 3's
// own directive table ("an ASCII string with an automatic \0
// terminator" vs. "a raw ASCII string, no terminator").
DATA_STRINGZ
    : '.ASCIZ'
    | '.STRING'
    ;

// .WORD's size is the machine file's (syntaxes.gas.word: 4 bytes on
// RISC-V and OR1K, plan 0.2:E2.T2); .SHORT and .HALF are always 2.
DATA_WORD
    : '.WORD'
    ;

DATA_SHORT
    : '.SHORT'
    | '.HALF'
    ;

DATA_LONG
    : '.LONG'
    | '.INT'
    ;

DATA_QUAD
    : '.QUAD'
    ;

// An address-sized slot (machine.addressBits, rounded up to a power of
// two bytes); .dc.a is GAS's name for it.
DATA_ADDR
    : '.ADDR'
    | '.DC.A'
    ;

// A dotted section name, e.g. .data or .rodata.str. Defined after every
// '.'-keyword: on an equal-length match ANTLR picks the earlier rule, so
// .ORG and the rest stay keywords.
SECTION_NAME
    : '.' [_A-Z] [_A-Z0-9.$]*
    ;

/*
* opcodes
*  .. see NAME ..
*/


REG : 'R'[0-9]+
    ;

// '$' as GNU as takes it, though never first: in AT&T it opens an immediate.
NAME
    : [_A-Z] [_A-Z0-9.$]*
    ;

// 1b, 1f: a numbered label's nearest definition before or after.
LABEL_REF
    : [0-9]+ [BF]
    ;

NUMBER
    : [0-9]+
    ;

BYTE
    : '0X' [0-9A-F][0-9A-F]
    ;

HEX
    : '0X' [0-9A-F]* /*TODO: MHW  add support HEX and BYTE for 9h and 0ah ('H')? */
    ;

// `#` is GAS/AT&T's own comment char (ROADMAP.md Ticket 4) -- shared
// unconditionally, not gated to AT&T mode: an Intel-syntax file simply
// never happens to use it unless written that way.
COMMENT
    : (';' | '--' | '#') ~ [\r\n]*
    ;

// GAS's escapes: \n, \t, \", \\, \NNN (octal), \xHH, ...
STRING
    : '"' (~ ["\\\r\n] | '\\' ~ [\r\n])* '"'
    ;

EOL
    : [\r\n]+
    ;

WS
    : [ \t]+
    ;
