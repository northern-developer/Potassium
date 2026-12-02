/* Position-independent code's ways to data and code (plan 0.2:E2.A5):
   a library's variables and functions through the GOT, this file's own
   by their offset from it, and a call through the PLT. */
extern int shared_counter;
extern int shared_table[16];
extern void library_call(int);
static int private_count = 1;
int exported_total;
int (*hook)(int);

int read_shared(void) { return shared_counter + shared_table[3]; }

void bump(int n) {
    shared_counter += n;
    private_count += n;
    exported_total += private_count;
}

void call_out(int n) {
    library_call(n);
    if (hook) {
        hook(n);
    }
}

void *address_of_library(void) { return (void *)library_call; }

int *address_of_table(void) { return &shared_table[2]; }
