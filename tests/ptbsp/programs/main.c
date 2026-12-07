/* main for ptbsp's start-up test, in C (plan 0.3:E6.T2), built
 * -ffreestanding and linked with --defsym __data_source=source, so
 * _start must copy .data from `source`. Returns 1 if .data wasn't copied,
 * 2 if .bss isn't zero, else 0. `source` is larger than any small-data
 * limit, so it stays in .rodata, outside the .data it is copied into. */
const unsigned source[4] = {0x12345678u, 0, 0, 0};

static volatile unsigned value = 0x11111111u;
static volatile unsigned zeroed[4];

int main(void) {
    if (value != 0x12345678u) {
        return 1;
    }
    for (int i = 0; i < 4; ++i) {
        if (zeroed[i] != 0) {
            return 2;
        }
    }
    return 0;
}
