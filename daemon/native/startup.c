#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

struct boot_buffers {
    uint8_t *profile, *compatible, *groups, *path;
    uint8_t *serial, *gpio, *firmware;
    uint8_t *parser, *info, *base, *held;
};

static uint8_t profile[2048], compatible[1024], groups[8192], path[1100];
static uint8_t serial[2049], gpio[2049], firmware[2049];
static uint8_t parser[260], info[6], base[255], held[255];

const struct boot_buffers *sinty_matrix_daemon_boot_buffers(void)
{
    static const struct boot_buffers buffers = {
        .profile = profile, .compatible = compatible, .groups = groups, .path = path,
        .serial = serial, .gpio = gpio, .firmware = firmware, .parser = parser,
        .info = info, .base = base, .held = held,
    };
    return &buffers;
}

int32_t sinty_matrix_daemon_read_file(const uint8_t *name, uint8_t *buffer, size_t capacity)
{
    const int fd = open((const char *) name, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    size_t count = 0;
    while (count < capacity) {
        const ssize_t size = read(fd, buffer + count, capacity - count);
        if (size <= 0)
            break;
        count += (size_t) size;
    }
    close(fd);
    return (int32_t) count;
}

uint8_t *sinty_matrix_daemon_log_text(void)
{
    static uint8_t line[512];
    return line;
}

void sinty_matrix_daemon_log_line(const uint8_t *line, bool kernel_log)
{
    const size_t count = strlen((const char *) line);
    const ssize_t stderr_size = write(STDERR_FILENO, line, count);
    (void) stderr_size;
    if (!kernel_log)
        return;

    const int kernel = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (kernel >= 0) {
        const ssize_t kernel_size = write(kernel, line, count);
        (void) kernel_size;
        close(kernel);
    }
}
