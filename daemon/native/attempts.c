#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static const char attempts_path[] = "/run/sinty-matrix/flash-attempts";
static uint8_t attempts_text[16];

static void write_log(int fd, const char *line, size_t count)
{
    const ssize_t sent = write(fd, line, count);
    (void) sent;
}

uint8_t *sinty_matrix_attempts_text(void)
{
    return attempts_text;
}

int32_t sinty_matrix_attempts_read(void)
{
    const int fd = open(attempts_path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;

    size_t count = 0;
    while (count < sizeof(attempts_text)) {
        const ssize_t size = read(fd, attempts_text + count, sizeof(attempts_text) - count);
        if (size <= 0)
            break;
        count += (size_t) size;
    }
    close(fd);
    return (int32_t) count;
}

void sinty_matrix_attempts_write(uint32_t count)
{
    mkdir("/run/sinty-matrix", 0755);
    char text[16];
    const int size = snprintf(text, sizeof(text), "%u\n", count);
    const int fd = open(attempts_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd >= 0) {
        write_log(fd, text, (size_t) size);
        close(fd);
    }
}

void sinty_matrix_attempts_log(int32_t event, uint32_t count, uint16_t version)
{
    char line[256];
    int length;
    switch (event) {
    case 1:
        length = snprintf(line, sizeof(line),
            "sinty-matrixd: %u flash attempts did not bring up firmware %u; the next boot tries again\n",
            count, (unsigned) version);
        break;
    case 2:
        length = snprintf(line, sizeof(line),
            "sinty-matrixd: flashing the matrix controller with firmware %u\n", (unsigned) version);
        break;
    default:
        length = snprintf(line, sizeof(line),
            "sinty-matrixd: the controller did not answer after flashing\n");
    }
    write_log(STDERR_FILENO, line, (size_t) length);
    const int kernel = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (kernel >= 0) {
        write_log(kernel, line, (size_t) length);
        close(kernel);
    }
}
