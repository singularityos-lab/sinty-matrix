#include "sinty_matrix_firmware.h"

// DEVICE-FIX(uno-q): the matrix LEDs sit on PF0..PF10 pin pairs, other pairs light the wrong pixel
static const uint16_t pairs[104] = {
    0x0001, 0x0100, 0x0002, 0x0200, 0x0102, 0x0201, 0x0003, 0x0300, 0x0103, 0x0301,
    0x0203, 0x0302, 0x0004, 0x0400, 0x0104, 0x0401, 0x0204, 0x0402, 0x0304, 0x0403,
    0x0005, 0x0500, 0x0105, 0x0501, 0x0205, 0x0502, 0x0305, 0x0503, 0x0405, 0x0504,
    0x0006, 0x0600, 0x0106, 0x0601, 0x0206, 0x0602, 0x0306, 0x0603, 0x0406, 0x0604,
    0x0506, 0x0605, 0x0007, 0x0700, 0x0107, 0x0701, 0x0207, 0x0702, 0x0307, 0x0703,
    0x0407, 0x0704, 0x0507, 0x0705, 0x0607, 0x0706, 0x0008, 0x0800, 0x0108, 0x0801,
    0x0208, 0x0802, 0x0308, 0x0803, 0x0408, 0x0804, 0x0508, 0x0805, 0x0608, 0x0806,
    0x0708, 0x0807, 0x0009, 0x0900, 0x0109, 0x0901, 0x0209, 0x0902, 0x0309, 0x0903,
    0x0409, 0x0904, 0x0509, 0x0905, 0x0609, 0x0906, 0x0709, 0x0907, 0x0809, 0x0908,
    0x000a, 0x0a00, 0x010a, 0x0a01, 0x020a, 0x0a02, 0x030a, 0x0a03, 0x040a, 0x0a04,
    0x050a, 0x0a05, 0x060a, 0x0a06,
};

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

void sinty_matrix_firmware_tick(void)
{
    static sinty_matrix_firmware_ScanState scan;
    GPIOF_MODER &= ~MATRIX_MASK;
    const uint16_t slot = scan.Slot;
    const uint8_t level = frame[slot];
    const uint8_t brightness = limit;
    if (sinty_matrix_firmware_scan(&scan, level, brightness)) {
        const uint16_t pair = pairs[slot];
        const uint32_t high = pair >> 8;
        const uint32_t low = pair & 0xffu;
        GPIOF_BSRR = (1u << high) | (1u << (low + 16));
        GPIOF_MODER |= (1u << (high * 2)) | (1u << (low * 2));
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
