#define _GNU_SOURCE
#include "swd.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

_Static_assert(sizeof(struct gpio_v2_line_attribute) == 16, "GPIO attribute size");
_Static_assert(sizeof(struct gpio_v2_line_config_attribute) == 24, "GPIO config attribute size");
_Static_assert(sizeof(struct gpio_v2_line_config) == 272, "GPIO config size");
_Static_assert(sizeof(struct gpio_v2_line_request) == 592, "GPIO request size");
_Static_assert(GPIO_V2_GET_LINE_IOCTL == 0xc250b407, "GPIO request code");

static const char *failure_operation;
static int failure_errno;
static uint8_t link_data[512];

static bool gpio_ioctl(int fd, unsigned long request, void *arg, const char *operation)
{
    while (ioctl(fd, request, arg) < 0) {
        if (errno == EINTR)
            continue;
        failure_errno = errno;
        failure_operation = operation;
        return false;
    }
    return true;
}

uint8_t *sinty_matrix_gpio_link_data(void)
{
    return link_data;
}

int32_t sinty_matrix_gpio_read_link(const uint8_t *path)
{
    return (int32_t) readlink((const char *) path, (char *) link_data, sizeof(link_data));
}

int32_t sinty_matrix_gpio_open_chip(const uint8_t *path)
{
    return open((const char *) path, O_RDWR | O_CLOEXEC);
}

int32_t sinty_matrix_gpio_request(int32_t chip, uint32_t clock, uint32_t data, uint32_t reset)
{
    struct gpio_v2_line_request request = {
        .offsets = { clock, data, reset },
        .consumer = "sinty-matrixd",
        .config = {
            .flags = GPIO_V2_LINE_FLAG_OUTPUT,
            .num_attrs = 1,
            .attrs = { { .attr = { .id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES, .values = 4 }, .mask = 7 } },
        },
        .num_lines = 3,
    };
    return gpio_ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &request, "request the lines")
        ? request.fd : -1;
}

bool sinty_matrix_gpio_config(int32_t fd, uint64_t outputs, uint64_t bits, bool drive)
{
    struct gpio_v2_line_config config = { .flags = GPIO_V2_LINE_FLAG_OUTPUT };
    const uint64_t inputs = 7u & ~outputs;
    // DEVICE-FIX(uno-q): stale attributes are rejected when SWDIO returns to output mode.
    if (inputs) {
        config.attrs[config.num_attrs++] = (struct gpio_v2_line_config_attribute) {
            .attr = { .id = GPIO_V2_LINE_ATTR_ID_FLAGS, .flags = GPIO_V2_LINE_FLAG_INPUT },
            .mask = inputs,
        };
    }
    config.attrs[config.num_attrs++] = (struct gpio_v2_line_config_attribute) {
        .attr = { .id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES, .values = bits },
        .mask = outputs,
    };
    return gpio_ioctl(fd, GPIO_V2_LINE_SET_CONFIG_IOCTL, &config,
        drive ? "drive swdio" : "release swdio");
}

bool sinty_matrix_gpio_set(int32_t fd, uint64_t mask, uint64_t bits)
{
    struct gpio_v2_line_values values = { .bits = bits, .mask = mask };
    return gpio_ioctl(fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &values, "set the lines");
}

int32_t sinty_matrix_gpio_get(int32_t fd, uint64_t mask)
{
    struct gpio_v2_line_values values = { .mask = mask };
    if (!gpio_ioctl(fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &values, "read swdio"))
        return -1;
    return (values.bits & values.mask) != 0;
}

extern bool sinty_matrix_gpio_lines_set(void *, uint64_t, uint64_t);
extern int32_t sinty_matrix_gpio_lines_get(void *, uint8_t);
extern bool sinty_matrix_gpio_lines_direction(void *, uint8_t, bool);

struct matrix_pins *sinty_matrix_gpio_attach(void *state)
{
    static struct matrix_pins pins = {
        .set = sinty_matrix_gpio_lines_set,
        .get = sinty_matrix_gpio_lines_get,
        .direction = sinty_matrix_gpio_lines_direction,
    };
    pins.state = state;
    return &pins;
}

uint8_t *sinty_matrix_gpio_image(void)
{
    return malloc(1048576);
}

void sinty_matrix_gpio_release(void *image)
{
    free(image);
}

void sinty_matrix_gpio_close(int32_t fd)
{
    close(fd);
}

const uint8_t *sinty_matrix_gpio_failure_operation(void)
{
    return (const uint8_t *) failure_operation;
}

const uint8_t *sinty_matrix_gpio_failure_error(void)
{
    return (const uint8_t *) strerrorname_np(failure_errno);
}
