#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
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

void sinty_matrix_daemon_profile_path(uint8_t *output, const uint8_t *name, size_t count)
{
    snprintf((char *) output, sizeof(path), "/usr/share/sinty-matrix/devices/%.*s.conf",
        (int) count, (const char *) name);
}

const char *sinty_matrix_daemon_error_name(int32_t code)
{
    switch (code) {
    case 1: return "Malformed";
    case 2: return "InvalidCharacter";
    case 3: return "Overflow";
    case 4: return "NoProfile";
    case 5: return "Open";
    case 6: return "Termios";
    case 7: return "Socket";
    case 8: return "Bind";
    case 9: return "Listen";
    default: return "Unknown";
    }
}

void sinty_matrix_daemon_log_line(const char *line, size_t count)
{
    if (count >= 512)
        return;
    const ssize_t stderr_size = write(STDERR_FILENO, line, count);
    (void) stderr_size;
    const int kernel = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (kernel >= 0) {
        const ssize_t kernel_size = write(kernel, line, count);
        (void) kernel_size;
        close(kernel);
    }
}

void sinty_matrix_daemon_log_path(const uint8_t *name, int32_t code)
{
    char line[512];
    const char *reason = code == 4 ? "cannot read" : sinty_matrix_daemon_error_name(code);
    const int count = snprintf(line, sizeof(line), "sinty-matrixd: %s: %s\n", (const char *) name,
        reason);
    sinty_matrix_daemon_log_line(line, (size_t) count);
}

void sinty_matrix_daemon_log_absent(void)
{
    static const char line[] = "sinty-matrixd: this device has no LED matrix\n";
    sinty_matrix_daemon_log_line(line, sizeof(line) - 1);
}

void sinty_matrix_daemon_log_matrix(uint8_t width, uint8_t height, uint8_t levels, uint16_t version)
{
    char line[512];
    const int count = snprintf(line, sizeof(line), "sinty-matrixd: matrix %ux%u, %u levels, firmware %u\n",
        (unsigned) width, (unsigned) height, (unsigned) levels, (unsigned) version);
    sinty_matrix_daemon_log_line(line, (size_t) count);
}

void sinty_matrix_daemon_log_frame(int32_t status)
{
    char line[512];
    const int count = snprintf(line, sizeof(line), "sinty-matrixd: frame: %s\n",
        status == 1 ? "Stalled" : "Write");
    sinty_matrix_daemon_log_line(line, (size_t) count);
}
