#define _POSIX_C_SOURCE 200809L
#include "sinty_matrix_ctl.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

int32_t sinty_matrix_ctl_open(void)
{
    const int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return -1;
    const struct sockaddr_un address = {
        .sun_family = AF_UNIX,
        .sun_path = "/run/sinty-matrix/socket",
    };
    if (connect(fd, (const struct sockaddr *) &address, sizeof(address)) < 0) {
        close(fd);
        return -2;
    }
    return fd;
}

bool sinty_matrix_ctl_send(int32_t fd, uint8_t kind, const uint8_t *payload, size_t count)
{
    struct iovec pieces[] = { { &kind, 1 }, { (void *) payload, count } };
    const struct msghdr message = { .msg_iov = pieces, .msg_iovlen = 2 };
    return sendmsg(fd, &message, MSG_NOSIGNAL) >= 0;
}

int32_t sinty_matrix_ctl_receive(int32_t fd, uint8_t *buffer)
{
    return (int32_t) recv(fd, buffer, 64, 0);
}

void sinty_matrix_ctl_show(uint8_t width, uint8_t height, uint8_t levels, uint8_t version,
    uint16_t firmware)
{
    printf("%ux%u, %u levels, protocol %u, firmware %u\n", (unsigned) width, (unsigned) height,
        (unsigned) levels, (unsigned) version, (unsigned) firmware);
}

int32_t sinty_matrix_ctl_error(const uint8_t *message)
{
    printf("sinty-matrixctl: %s\n", (const char *) message);
    return 1;
}

int32_t sinty_matrix_ctl_usage(void)
{
    puts("usage: sinty-matrixctl info\n"
         "       sinty-matrixctl clear\n"
         "       sinty-matrixctl brightness 0-7\n"
         "       sinty-matrixctl fill 0-7\n"
         "       sinty-matrixctl levels\n"
         "       sinty-matrixctl demo [seconds]");
    return 2;
}

void sinty_matrix_ctl_sleep(void)
{
    const struct timespec time = { .tv_nsec = 40000000 };
    nanosleep(&time, NULL);
}

int32_t sinty_matrix_ctl_compare(const uint8_t *left, const uint8_t *right)
{
    return strcmp((const char *) left, (const char *) right);
}

int main(int argc, char **argv)
{
    const uint8_t *command = argc > 1 ? (const uint8_t *) argv[1] : NULL;
    const uint8_t *argument = argc > 2 ? (const uint8_t *) argv[2] : NULL;
    uint8_t incoming[64], pixels[1024];
    return sinty_matrix_ctl_run(command, argument, incoming, pixels);
}
