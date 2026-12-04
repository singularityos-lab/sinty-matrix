#include "foundation/freestanding.h"

static fdn_context foreground = FDN_CONTEXT_INIT;
static fdn_context interrupt = FDN_CONTEXT_INIT;

fdn_context *fdn_hook_context(void)
{
    uint32_t exception;
    // DEVICE-FIX(uno-q): SysTick would overwrite the foreground frame chain without its own context.
    __asm__ volatile ("mrs %0, ipsr" : "=r"(exception));
    return exception ? &interrupt : &foreground;
}

_Noreturn void fdn_hook_panic(fdn_string message, const fdn_panic_location *location)
{
    (void) message;
    (void) location;
    for (;;) {
        __asm__ volatile ("");
    }
}

// DEVICE-FIX(uno-q): Clang's aligned copies need this on bare metal.
void __aeabi_memcpy4(void *destination, const void *source, size_t count)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    for (size_t index = 0; index < count; ++index) {
        out[index] = in[index];
    }
}
