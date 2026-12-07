/* A handler in C (plan 0.3:E6.T3), built freestanding for either CPU: main
 * runs a syscall, syscall_handler(frame) reads the trap number from frame[0]
 * and puts a result in the saved return register, which the trap entry
 * restores. The frame's layout is generated into board.inc:
 *   OR1K: the return register is r11, PTBSP_FRAME_R11 = 0x2C, index 11; the
 *         syscall exception's number is 12; l.sys saves the next PC.
 *   RV32I: the return register is a0 = x10, PTBSP_FRAME_R10 = 0x20, index 8;
 *         the number is 11 (ecall from machine mode); ECALL saves its own
 *         address, so the handler adds 4 to the PC, frame[2].
 * main returns 0 when the result came back, 1 if it didn't, 2 if the
 * handler saw another number. */
#if defined(__or1k__)
enum { kNumber = 12, kResultIndex = 11 };
#elif defined(__riscv)
enum { kNumber = 11, kResultIndex = 8 };
#else
#error "no frame layout for this processor"
#endif

enum { kMagic = 0x5A000000u };

void syscall_handler(unsigned* frame) {
    frame[kResultIndex] = kMagic + frame[0];
#if defined(__riscv)
    frame[2] += 4;
#endif
}

int main(void) {
#if defined(__or1k__)
    register unsigned result __asm__("r11") = 0;
    __asm__ volatile("l.sys 0" : "+r"(result) : : "memory");
#else
    register unsigned result __asm__("a0") = 0;
    __asm__ volatile("ecall" : "+r"(result) : : "memory");
#endif
    if (result == 0) {
        return 1;
    }
    return result == kMagic + kNumber ? 0 : 2;
}
