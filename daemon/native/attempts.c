#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char attempts_path[] = "/run/sinty-matrix/flash-attempts";
static uint8_t attempts_text[16];
static uint8_t log_text[128];

static void write_log(int fd, const uint8_t *line, size_t count)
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

void sinty_matrix_attempts_write(const uint8_t *text)
{
    mkdir("/run/sinty-matrix", 0755);
    const int fd = open(attempts_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd >= 0) {
        write_log(fd, text, strlen((const char *) text));
        close(fd);
    }
}

uint8_t *sinty_matrix_attempts_log_text(void)
{
    return log_text;
}

void sinty_matrix_attempts_log(const uint8_t *line)
{
    const size_t length = strlen((const char *) line);
    write_log(STDERR_FILENO, line, length);
    const int kernel = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (kernel >= 0) {
        write_log(kernel, line, length);
        close(kernel);
    }
}
