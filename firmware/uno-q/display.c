#include "sinty_matrix_firmware.h"

static volatile uint8_t frame[104];
static volatile uint8_t limit = 7;

void sinty_matrix_firmware_write_frame(uint16_t slot, uint8_t value)
{
    frame[slot] = value;
}

void sinty_matrix_firmware_write_brightness(uint8_t value)
{
    limit = value;
}

// DEVICE-FIX(uno-q): other GPIO ports cannot blank or drive the UNO Q pin matrix.
#define GPIOF_MODER (*(volatile uint32_t *) 0x42021400u)
#define GPIOF_BSRR (*(volatile uint32_t *) 0x42021418u)
#define MATRIX_MASK ((1u << 22) - 1u)

static struct drive {
    uint32_t output;
    uint32_t mode;
} drive_masks[104];

void sinty_matrix_firmware_set_drive(size_t slot, uint32_t output, uint32_t mode)
{
    drive_masks[slot] = (struct drive){ .output = output, .mode = mode };
}

void sinty_matrix_firmware_tick(void)
{
    static sinty_matrix_firmware_ScanState scan;
    GPIOF_MODER &= ~MATRIX_MASK;
    const uint16_t slot = scan.Slot;
    const uint8_t level = frame[slot];
    const uint8_t brightness = limit;
    if (sinty_matrix_firmware_scan(&scan, level, brightness)) {
        const struct drive drive = drive_masks[slot];
        GPIOF_BSRR = drive.output;
        GPIOF_MODER |= drive.mode;
    }
}

uint8_t *sinty_matrix_firmware_tx_buffer(void)
{
    static uint8_t bytes[260];
    return bytes;
}

uint8_t *sinty_matrix_firmware_info_buffer(void)
{
    static uint8_t bytes[6];
    return bytes;
}
