#include "sinty_matrix_daemon.h"
#include "swd.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { image_start = 0x08000000, bank_size = 128 * 8192 };
static const uint32_t controller_id = 0x0be12477;

enum state { idle, request, turnaround, ack, read_data, write_turn, write_data };

struct target {
    uint32_t flash[bank_size / 4];
    uint32_t dpidr, ctrl, rdbuff, ap_buf, csw, tar, monitor, control, writes;
    uint32_t value, ones;
    uint64_t pins;
    uint8_t req, bits, index, reply, key_step;
    enum state state;
    bool out, driving, host_drives, halted, locked;
};

static struct target device;

static uint32_t load(struct target *target, uint32_t address)
{
    switch (address) {
    case 0x40022020: return 0;
    case 0x40022028: return target->control;
    case 0xe000edf0: return target->halted ? 1u << 17 : 0;
    case 0xe000edfc: return target->monitor;
    }
    if (address >= image_start && address - image_start < bank_size)
        return target->flash[(address - image_start) / 4];
    return 0;
}

static void store(struct target *target, uint32_t address, uint32_t value)
{
    switch (address) {
    case 0x40022008:
        if (!target->key_step && value == 0x45670123) {
            target->key_step = 1;
        } else {
            if (target->key_step == 1 && value == 0xcdef89ab) {
                target->locked = false;
                target->control &= ~(1u << 31);
            }
            target->key_step = 0;
        }
        return;
    case 0x40022028:
        if (!target->locked) {
            target->control = value;
            target->locked = (value & (1u << 31)) != 0;
            if ((value & (1u << 16)) && (value & 2)) {
                const uint32_t page = (value >> 3) & 127;
                memset(target->flash + page * 2048, 255, 8192);
            }
        }
        return;
    case 0xe000edf0:
        target->halted = (value & 2) && (value >> 16) == 0xa05f;
        return;
    case 0xe000edfc:
        target->monitor = value;
        return;
    }
    if (address >= image_start && address - image_start < bank_size &&
        !target->locked && (target->control & 1)) {
        target->flash[(address - image_start) / 4] = value;
        ++target->writes;
    }
}

static uint32_t read_reg(struct target *target, bool ap, uint8_t address)
{
    if (ap) {
        const uint32_t previous = target->ap_buf;
        switch (address) {
        case 0: target->ap_buf = target->csw; break;
        case 4: target->ap_buf = target->tar; break;
        case 12: target->ap_buf = load(target, target->tar); break;
        default: target->ap_buf = 0;
        }
        target->rdbuff = target->ap_buf;
        return previous;
    }
    switch (address) {
    case 0: return target->dpidr;
    case 4: return target->ctrl | ((target->ctrl & 0x50000000u) << 1);
    case 12: return target->rdbuff;
    default: return 0;
    }
}

static void write_reg(struct target *target, bool ap, uint8_t address, uint32_t value)
{
    if (ap) {
        switch (address) {
        case 0: target->csw = value; break;
        case 4: target->tar = value; break;
        case 12: store(target, target->tar, value); break;
        }
    } else if (address == 4) {
        target->ctrl = value;
    }
}

static unsigned parity(uint32_t value)
{
    unsigned odd = 0;
    for (; value; value &= value - 1)
        odd ^= 1;
    return odd;
}

static void edge(struct target *target, bool host)
{
    target->ones = target->host_drives && host ? target->ones + 1 : 0;
    if (target->ones >= 50) {
        target->state = idle;
        target->driving = false;
        return;
    }
    switch (target->state) {
    case idle:
        if (target->host_drives && host) {
            target->state = request;
            target->req = target->bits = 1;
        }
        break;
    case request:
        target->req |= (uint8_t) host << target->bits++;
        if (target->bits == 8) {
            const uint8_t r = target->req;
            if ((r & 0x40) || !(r & 0x80) || parity(r & 0x1e) != ((r >> 5) & 1u)) {
                target->state = idle;
            } else {
                if (r & 4)
                    target->value = read_reg(target, (r & 2) != 0, (r >> 1) & 12);
                target->state = turnaround;
            }
        }
        break;
    case turnaround:
        target->driving = true;
        target->out = (target->reply & 1) != 0;
        target->index = 1;
        target->state = ack;
        break;
    case ack:
        if (target->index < 3) {
            target->out = ((target->reply >> target->index++) & 1) != 0;
        } else if (target->req & 4) {
            target->out = (target->value & 1) != 0;
            target->index = 1;
            target->state = read_data;
        } else {
            target->driving = false;
            target->state = write_turn;
        }
        break;
    case read_data:
        if (target->index < 32)
            target->out = ((target->value >> target->index) & 1) != 0;
        else if (target->index == 32)
            target->out = parity(target->value) != 0;
        else {
            target->driving = false;
            target->state = idle;
        }
        ++target->index;
        break;
    case write_turn:
        target->value = target->index = 0;
        target->state = write_data;
        break;
    case write_data:
        if (target->index < 32) {
            target->value |= (uint32_t) host << target->index++;
        } else {
            if (parity(target->value) == (unsigned) host)
                write_reg(target, (target->req & 2) != 0, (target->req >> 1) & 12, target->value);
            target->state = idle;
        }
        break;
    }
}

static bool set(void *state, uint64_t mask, uint64_t bits)
{
    struct target *target = state;
    const uint64_t before = target->pins;
    target->pins = (before & ~mask) | (bits & mask);
    if (!(before & 1) && (target->pins & 1))
        edge(target, (target->pins & 2) != 0);
    return true;
}

static int32_t get(void *state, uint8_t line)
{
    struct target *target = state;
    assert(line == 1);
    return !target->driving || target->out;
}

static bool direction(void *state, uint8_t line, bool output)
{
    struct target *target = state;
    assert(line == 1);
    target->host_drives = output;
    return true;
}

static struct matrix_pins initialize(uint32_t id, uint8_t reply)
{
    struct target *target = &device;
    memset(target, 0, sizeof(*target));
    memset(target->flash, 255, sizeof(target->flash));
    target->dpidr = id;
    target->reply = reply;
    target->csw = 0x23000040;
    target->pins = 4;
    target->host_drives = true;
    target->locked = true;
    target->control = 1u << 31;
    return (struct matrix_pins) { .state = target, .set = set, .get = get, .direction = direction };
}

int main(void)
{
    struct matrix_pins pins = initialize(controller_id, 1);
    uint8_t image[9000];
    for (size_t i = 0; i < sizeof(image); ++i)
        image[i] = (uint8_t) (i * 7 + 3);
    device.flash[8192 / 4] = 0x12345678;
    assert(sinty_matrix_flash_image(&pins, image, sizeof(image)) == 0);
    assert(device.locked && !device.halted);
    assert(device.writes == (sizeof(image) + 15) / 16 * 4);
    for (size_t i = 0; i < sizeof(image); i += 4) {
        uint32_t expected = 0;
        for (size_t j = 0; j < 4; ++j)
            expected |= (uint32_t) image[i + j] << (8 * j);
        assert(device.flash[i / 4] == expected);
    }
    puts("two-page flash and verify passed");

    pins = initialize(0x2ba01477, 1);
    assert(sinty_matrix_flash_image(&pins, image, 64) == 11);
    assert(device.writes == 0);
    puts("wrong controller identity passed");

    pins = initialize(controller_id, 4);
    sinty_matrix_daemon_SwdWord reply;
    sinty_matrix_swd_connect(&pins, &reply);
    assert(reply.Status == 1);
    puts("FAULT reply passed");

    pins = initialize(controller_id, 1);
    static uint8_t oversized[bank_size + 1];
    assert(sinty_matrix_flash_image(&pins, oversized, sizeof(oversized)) == 10);
    assert(device.locked && !device.halted && device.writes == 0);
    puts("restart after failed flash passed");
}
