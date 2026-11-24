/* E2.T1's survey of compiler output (plan 0.2): clang's assembly for this, at -O0 and
   -O2 -fno-vectorize -fno-slp-vectorize, AT&T and Intel, must assemble unmodified and match
   llvm-mc's object (tests/cmake/compiler_reference.cmake). */
int sum(const int *a, int n) { int s = 0; for (int i = 0; i < n; i++) s += a[i]; return s; }
unsigned long long mulsum(unsigned long long x, unsigned long long y) { return x * y + (x >> 3); }
int classify(int c) {
    switch (c) { case 0: return 10; case 1: return 20; case 2: return 7; case 3: return 99; case 4: return 1; default: return -1; }
}
