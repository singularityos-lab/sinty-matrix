#define _GNU_SOURCE
#include "sinty_matrix_daemon.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern size_t sinty_matrix_serial_termios_size(void);

static uint32_t random_value(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    return *state = value;
}

static bool push_packet(sinty_matrix_daemon_MatrixParser *parser, uint8_t *frame,
    const uint8_t *packet, size_t count)
{
    for (size_t i = 0; i + 1 < count; ++i)
        assert(!sinty_matrix_push(frame, parser, packet[i]));
    return sinty_matrix_push(frame, parser, packet[count - 1]);
}

static void protocol(void)
{
    uint8_t frame[260], packet[260], payload[255];
    sinty_matrix_daemon_MatrixParser parser = { 0 };
    for (size_t i = 0; i < 104; ++i)
        payload[i] = i % 8;
    size_t count = sinty_matrix_encode(packet, sizeof(packet), 16, payload, 104);
    assert(count == 109);
    const uint8_t prefix[] = { 0, 0xa5, 0x13 };
    for (size_t i = 0; i < sizeof(prefix); ++i)
        assert(!sinty_matrix_push(frame, &parser, prefix[i]));
    assert(push_packet(&parser, frame, packet, count));
    assert(frame[2] == 16 && frame[3] == 104 && memcmp(frame + 4, payload, 104) == 0);

    const uint8_t brightness = 5;
    count = sinty_matrix_encode(packet, sizeof(packet), 17, &brightness, 1);
    packet[4] ^= 1;
    assert(!push_packet(&parser, frame, packet, count));
    count = sinty_matrix_encode(packet, sizeof(packet), 1, payload, 0);
    assert(push_packet(&parser, frame, packet, count));
    assert(frame[2] == 1 && frame[3] == 0);

    _Static_assert(sizeof(sinty_matrix_daemon_MatrixInfo) == 6, "info size");
    _Static_assert(offsetof(sinty_matrix_daemon_MatrixInfo, Firmware) == 4, "info firmware offset");

    uint32_t seed = 0xa55a;
    for (unsigned trial = 0; trial < 5000; ++trial) {
        const size_t noise = random_value(&seed) % 601;
        for (size_t i = 0; i < noise; ++i) {
            sinty_matrix_push(frame, &parser, (uint8_t) random_value(&seed));
            assert(parser.Length < sizeof(frame));
        }
        for (size_t i = 0; i < sizeof(frame); ++i)
            sinty_matrix_push(frame, &parser, 0);
        const size_t length = random_value(&seed) % 256;
        for (size_t i = 0; i < length; ++i)
            payload[i] = (uint8_t) random_value(&seed);
        const uint8_t kind = (uint8_t) random_value(&seed);
        count = sinty_matrix_encode(packet, sizeof(packet), kind, payload, length);
        assert(count == length + 5);
        assert(push_packet(&parser, frame, packet, count));
        assert(frame[2] == kind && frame[3] == length);
        assert(memcmp(frame + 4, payload, length) == 0);
    }
    puts("packet round trip, CRC rejection, info layout and stream noise passed");
}

static void check_range(const uint8_t *text, sinty_matrix_daemon_ProfileRange range,
    const char *expected)
{
    assert(range.End - range.Start == strlen(expected));
    assert(memcmp(text + range.Start, expected, strlen(expected)) == 0);
}

static void profile(void)
{
    const uint8_t uno[] = "# UNO Q\nserial=/dev/ttyHS1\n"
        "gpio = 500000.pinctrl\nswclk=26\nswdio=25\nreset=38\n"
        "firmware=/usr/share/sinty-matrix/uno-q.bin";
    sinty_matrix_daemon_ParsedProfile parsed = { 0 };
    assert(sinty_matrix_parse_profile(uno, sizeof(uno) - 1, &parsed) == 0);
    check_range(uno, parsed.Serial, "/dev/ttyHS1");
    check_range(uno, parsed.Gpio, "500000.pinctrl");
    check_range(uno, parsed.Firmware, "/usr/share/sinty-matrix/uno-q.bin");
    assert(parsed.Clock == 26 && parsed.Data == 25 && parsed.Reset == 38);

    const char alphabet[] = "serialgpioswclkdreftmw=# \t\r\n0123456789-+/x";
    uint8_t text[256];
    uint32_t seed = 0x5eed;
    for (unsigned trial = 0; trial < 20000; ++trial) {
        const size_t length = random_value(&seed) % sizeof(text);
        for (size_t i = 0; i < length; ++i) {
            const uint32_t value = random_value(&seed);
            text[i] = value & 1 ? (uint8_t) alphabet[(value >> 1) % (sizeof(alphabet) - 1)]
                                : (uint8_t) (value >> 1);
        }
        parsed = (sinty_matrix_daemon_ParsedProfile) { 0 };
        const int32_t status = sinty_matrix_parse_profile(text, length, &parsed);
        if (status == 0)
            assert(parsed.Serial.Start < parsed.Serial.End && parsed.Serial.End <= length);
        else
            assert(status >= 1 && status <= 3);
    }
    puts("UNO Q profile and malformed input passed");
}

static void check_frame(int fd, uint8_t level)
{
    uint8_t bytes[64], frame[260];
    const ssize_t count = read(fd, bytes, sizeof(bytes));
    assert(count == 7);
    sinty_matrix_daemon_MatrixParser parser = { 0 };
    assert(push_packet(&parser, frame, bytes, (size_t) count));
    assert(frame[2] == 16 && frame[3] == 2 && frame[4] == level && frame[5] == level);
}

static void hold(void)
{
    int fds[2];
    assert(pipe2(fds, O_NONBLOCK) == 0);
    uint8_t base[255], held[255];
    sinty_matrix_daemon_DisplayState state = {
        .Fd = fds[1], .Pixels = 2, .Holder = -1,
        .Base = { .Frame = base, .Brightness = -1 },
        .Held = { .Frame = held, .Brightness = -1 },
    };
    sinty_matrix_daemon_display_apply(&state, 10, 16, (const uint8_t[]) { 1, 1 }, 2);
    check_frame(fds[0], 1);
    sinty_matrix_daemon_display_apply(&state, 20, 19, (const uint8_t[]) { 1 }, 1);
    sinty_matrix_daemon_display_apply(&state, 20, 16, (const uint8_t[]) { 2, 2 }, 2);
    sinty_matrix_daemon_display_apply(&state, 10, 16, (const uint8_t[]) { 3, 3 }, 2);
    check_frame(fds[0], 2);
    sinty_matrix_daemon_display_refresh(&state);
    check_frame(fds[0], 2);
    sinty_matrix_daemon_display_gone(&state, 20);
    check_frame(fds[0], 3);
    sinty_matrix_daemon_display_apply(&state, 10, 16, (const uint8_t[]) { 4, 4 }, 2);
    check_frame(fds[0], 4);
    close(fds[0]);
    close(fds[1]);
    puts("held display is restored on release");
}

int main(void)
{
    protocol();
    profile();
    hold();
    assert(sinty_matrix_serial_termios_size() == 36);
    assert(sinty_matrix_swd_request(false, true, 0) == 0xa5);
    assert(sinty_matrix_swd_request(false, false, 4) == 0xa9);
    assert(sinty_matrix_swd_request(false, true, 4) == 0x8d);
    assert(sinty_matrix_swd_request(false, true, 12) == 0xbd);
    assert(sinty_matrix_swd_request(true, true, 12) == 0x9f);
    puts("termios layout and ADIv5 request encoding passed");
}
