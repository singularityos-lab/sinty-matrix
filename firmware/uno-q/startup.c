#include "board.h"

extern const uint8_t __data_load[];
extern uint8_t __data_start[], __data_end[], __bss_start[], __bss_end[];
extern const uint8_t __stack_top[];

static _Noreturn void fault(void)
{
    for (;;) {
        __asm__ volatile ("");
    }
}

_Noreturn void reset(void)
{
    const uint8_t *load = __data_load;
    for (uintptr_t address = (uintptr_t) __data_start; address < (uintptr_t) __data_end; ++address)
        *(volatile uint8_t *) address = *load++;
    for (uintptr_t address = (uintptr_t) __bss_start; address < (uintptr_t) __bss_end; ++address)
        *(volatile uint8_t *) address = 0;

    uint8_t buffer[260];
    sinty_matrix_firmware_run(sinty_matrix_firmware_registers(), buffer, SINTY_MATRIX_FIRMWARE_VERSION);
    fault();
}

void sysTick(void)
{
    sinty_matrix_firmware_tick();
}

// DEVICE-FIX(uno-q): the STM32U5 cannot boot or handle SysTick without this vector layout.
__attribute__((section(".vectors"), used, aligned(4)))
const uintptr_t vectors[16] = {
    (uintptr_t) __stack_top,
    (uintptr_t) reset,
    (uintptr_t) fault, (uintptr_t) fault, (uintptr_t) fault,
    (uintptr_t) fault, (uintptr_t) fault,
    0, 0, 0, 0,
    (uintptr_t) fault, (uintptr_t) fault,
    0,
    (uintptr_t) fault, (uintptr_t) sysTick,
};
