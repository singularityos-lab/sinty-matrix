#include "sinty_matrix_daemon.h"
#include "swd.h"

#include <assert.h>
#include <errno.h>
#include <linux/gpio.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern int32_t sinty_matrix_gpio_request(int32_t, uint32_t, uint32_t, uint32_t);
extern struct matrix_pins *sinty_matrix_gpio_attach(void *);

static unsigned requests, configs, sets, gets;

static void zeros(const void *data, size_t count)
{
    const uint8_t *bytes = data;
    for (size_t i = 0; i < count; ++i)
        assert(bytes[i] == 0);
}

static void check_request(int fd, struct gpio_v2_line_request *request)
{
    assert(fd == 9);
    assert(request->num_lines == 3 && request->event_buffer_size == 0);
    assert(strcmp(request->consumer, "sinty-matrixd") == 0);
    assert(request->offsets[0] == 26 && request->offsets[1] == 25 && request->offsets[2] == 38);
    zeros(request->padding, sizeof(request->padding));
    zeros(request->offsets + 3, 61 * sizeof(request->offsets[0]));
    assert(request->config.flags == GPIO_V2_LINE_FLAG_OUTPUT);
    assert(request->config.num_attrs == 1);
    assert(request->config.attrs[0].attr.id == GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES);
    assert(request->config.attrs[0].attr.values == 4 && request->config.attrs[0].mask == 7);
    zeros(request->config.attrs + 1, 9 * sizeof(request->config.attrs[0]));
}

static void check_config(const struct gpio_v2_line_config *config)
{
    assert(config->flags == GPIO_V2_LINE_FLAG_OUTPUT);
    zeros(config->padding, sizeof(config->padding));
    const unsigned count = configs == 1 ? 2 : 1;
    assert(config->num_attrs == count);
    if (count == 2) {
        assert(config->attrs[0].attr.id == GPIO_V2_LINE_ATTR_ID_FLAGS);
        assert(config->attrs[0].attr.flags == GPIO_V2_LINE_FLAG_INPUT);
        assert(config->attrs[0].mask == 2);
    }
    const struct gpio_v2_line_config_attribute *values = &config->attrs[count - 1];
    assert(values->attr.id == GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES);
    assert(values->attr.values == (count == 2 ? 4u : 6u));
    assert(values->mask == (count == 2 ? 5u : 7u));
    zeros(config->attrs + count, (10 - count) * sizeof(config->attrs[0]));
}

int __wrap_ioctl(int fd, unsigned long request, ...)
{
    va_list args;
    va_start(args, request);
    void *data = va_arg(args, void *);
    va_end(args);
    if (request == GPIO_V2_GET_LINE_IOCTL) {
        struct gpio_v2_line_request *lines = data;
        check_request(fd, lines);
        if (++requests == 1) {
            errno = EINTR;
            return -1;
        }
        lines->fd = 42;
        return 0;
    }
    assert(fd == 42);
    if (request == GPIO_V2_LINE_SET_CONFIG_IOCTL) {
        ++configs;
        check_config(data);
        return 0;
    }
    if (request == GPIO_V2_LINE_SET_VALUES_IOCTL) {
        const struct gpio_v2_line_values *values = data;
        if (++sets == 1) {
            assert(values->mask == 1 && values->bits == 6);
            return 0;
        }
        errno = EIO;
        return -1;
    }
    assert(request == GPIO_V2_LINE_GET_VALUES_IOCTL);
    struct gpio_v2_line_values *values = data;
    assert(values->mask == 2 && values->bits == 0);
    ++gets;
    values->bits = 2;
    return 0;
}

int main(void)
{
    assert(sinty_matrix_gpio_request(9, 26, 25, 38) == 42);
    sinty_matrix_daemon_GpioLines lines = { .Fd = 42, .Outputs = 7, .Values = 4 };
    struct matrix_pins *pins = sinty_matrix_gpio_attach(&lines);
    assert(pins->direction(pins->state, 1, false));
    assert(pins->direction(pins->state, 1, false));
    assert(pins->set(pins->state, 3, 2));
    assert(pins->get(pins->state, 1) == 1);
    assert(pins->direction(pins->state, 1, true));
    assert(!pins->set(pins->state, 3, 2));
    assert(requests == 2 && configs == 2 && sets == 2 && gets == 1);
    puts("GPIO layout, interrupted request, mask, direction, values and I/O failure passed");
}
