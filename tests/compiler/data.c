/* E2.T1's survey of compiler output (plan 0.2): clang's assembly for this, at -O0 and
   -O2 -fno-vectorize -fno-slp-vectorize, AT&T and Intel, must assemble unmodified and match
   llvm-mc's object (tests/cmake/compiler_reference.cmake). */
static const char greeting[] = "hello, world";
int counter = 5;
static int hidden;
extern int external_value;
const char *message(void) { return greeting; }
int bump(void) { hidden += counter; return hidden + external_value; }
long table[4] = {1, 2, 3, 4};
long pick(int i) { return table[i & 3]; }
