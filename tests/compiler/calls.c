/* E2.T1's survey of compiler output (plan 0.2): clang's assembly for this, at -O0 and
   -O2 -fno-vectorize -fno-slp-vectorize, AT&T and Intel, must assemble unmodified and match
   llvm-mc's object (tests/cmake/compiler_reference.cmake). */
struct point { int x, y; short tag; char c; };
typedef int (*op)(int, int);
static int add(int a, int b) { return a + b; }
int apply(op f, int a, int b) { return f(a, b); }
int use(void) { return apply(add, 3, 4); }
int area(struct point p) { return p.x * p.y + p.tag + p.c; }
extern void sink(struct point *);
void make(void) { struct point p = {1, 2, 3, 'a'}; sink(&p); }
