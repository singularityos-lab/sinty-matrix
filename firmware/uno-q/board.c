#include "board.h"

// DEVICE-FIX(uno-q): using other register bases leaves the STM32U5 display and Linux UART offline.
#define RCC 0x46020c00u
#define PWR 0x46020800u
#define GPIOF 0x42021400u
#define GPIOG 0x42021800u
#define LPUART 0x46002400u
#define UART_STATUS (LPUART + 0x1cu)
#define UART_TX (LPUART + 0x28u)

static const sinty_matrix_firmware_BoardRegisters board = {
    .Flash = 0x40022000u,
    .ClockRange = RCC + 0x008u,
    .ClockStatus = RCC + 0x000u,
    .Ahb3 = RCC + 0x094u,
    .Supply = PWR + 0x010u,
    .Ahb2 = RCC + 0x08cu,
    .Apb3 = RCC + 0x0a8u,
    .MatrixMode = GPIOF + 0x00u,
    .MatrixSpeed = GPIOF + 0x08u,
    .SerialMode = GPIOG + 0x00u,
    .SerialAltLow = GPIOG + 0x20u,
    .SerialAltHigh = GPIOG + 0x24u,
    .SerialControl = LPUART + 0x00u,
    .SerialFlow = LPUART + 0x08u,
    .SerialBaud = LPUART + 0x0cu,
    .SerialStatus = UART_STATUS,
    .SerialClear = LPUART + 0x20u,
    .SerialRead = LPUART + 0x24u,
    .TickReload = 0xe000e014u,
    .TickValue = 0xe000e018u,
    .TickControl = 0xe000e010u,
};

const sinty_matrix_firmware_BoardRegisters *sinty_matrix_firmware_registers(void)
{
    return &board;
}

uint32_t sinty_matrix_firmware_read_register(uint32_t address)
{
    return *(volatile const uint32_t *) (uintptr_t) address;
}

void sinty_matrix_firmware_write_register(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *) (uintptr_t) address = value;
}

void sinty_matrix_firmware_send_byte(uint8_t byte)
{
    while ((sinty_matrix_firmware_read_register(UART_STATUS) & (1u << 7)) == 0) {}
    sinty_matrix_firmware_write_register(UART_TX, byte);
}
