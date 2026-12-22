/* The three-way check's GCC program (plan 0.3:E18.T60): integer work with no
   globals, division or jump tables, so GCC's output is Class I alone. */
typedef int (*binary)(int, int);

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }

__attribute__((noinline)) static int apply(binary f, int a, int b) { return f(a, b); }

__attribute__((noinline)) static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

static unsigned mix(unsigned x) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

static int classify(int c) {
    if (c < 0) return -1;
    if (c == 0) return 10;
    if (c < 3) return 20 + c;
    return 99;
}

int main(void) {
    volatile int words[8];
    volatile short halves[4];
    volatile signed char bytes[4];
    unsigned seed = 0x12345678u;
    int total = 0;
    for (int i = 0; i < 8; i++) {
        seed = mix(seed);
        words[i] = (int)seed * (i + 3);
    }
    for (int i = 0; i < 4; i++) {
        halves[i] = (short)(words[i] >> 7);
        bytes[i] = (signed char)(words[i + 4] >> 3);
    }
    for (int i = 0; i < 8; i++) total += words[i] >> (i & 7);
    for (int i = 0; i < 4; i++) total += halves[i] + bytes[i];
    total += apply(add, 3, 4) * apply(sub, 10, 3);
    total += fib(10);
    for (int c = -1; c < 5; c++) total += classify(c);
    total ^= (unsigned)total >> 3;
    return total;
}
