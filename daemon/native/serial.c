#define _GNU_SOURCE
#include <asm/ioctls.h>
#include <asm/termbits.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <unistd.h>

static uint8_t input[256];
static uint8_t output[260];

size_t sinty_matrix_serial_termios_size(void)
{
    return sizeof(struct termios);
}

int32_t sinty_matrix_serial_open(const uint8_t *path)
{
    int fd = open((const char *) path, O_RDWR | O_NOCTTY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return -1;

    struct termios settings;
    if (ioctl(fd, TCGETS, &settings) == 0) {
        settings.c_iflag = 0;
        settings.c_oflag = 0;
        settings.c_lflag = 0;
        settings.c_cflag = CS8 | CREAD | CLOCAL | B115200;
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 0;
        if (ioctl(fd, TCSETS, &settings) == 0) {
            ioctl(fd, TCFLSH, 2);
            return fd;
        }
    }

    close(fd);
    return -2;
}

uint8_t *sinty_matrix_serial_input(void)
{
    return input;
}

uint8_t *sinty_matrix_serial_output(void)
{
    return output;
}

int32_t sinty_matrix_serial_read(int32_t fd)
{
    return (int32_t) read(fd, input, sizeof(input));
}

int32_t sinty_matrix_serial_write(int32_t fd, const uint8_t *bytes, size_t count)
{
    ssize_t sent = write(fd, bytes, count);
    if (sent >= 0)
        return (int32_t) sent;
    if (errno == EINTR)
        return -2;
    if (errno == EAGAIN)
        return -3;
    return -1;
}

void sinty_matrix_serial_poll(int32_t fd, bool writable, int32_t timeout)
{
    struct pollfd descriptor = { .fd = fd, .events = writable ? POLLOUT : POLLIN };
    poll(&descriptor, 1, timeout);
}

extern int32_t sinty_matrix_serial_send(int32_t fd, uint8_t kind, const uint8_t *bytes, size_t count);

void sinty_matrix_daemon_transmit_brightness(int32_t fd, const uint8_t *value)
{
    sinty_matrix_serial_send(fd, 17, value, 1);
}
