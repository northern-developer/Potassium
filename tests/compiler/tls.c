/* Thread-local variables (plan 0.2:E3.A11), for GCC's local-exec TLS code:
   %tprel_hi, %tprel_add and %tprel_lo against them, in .tbss and .tdata.
   gcc-tls-rv32i assembles GCC's output with ptasm and with GNU as, and
   compares the objects (tests/cmake/gcc_reference.cmake). */
__thread int counter;
__thread int seeded = 5;
static __thread char buffer[16];
int bump(void) { counter += seeded; buffer[3] = 1; return counter; }
int *where(void) { return &seeded; }
