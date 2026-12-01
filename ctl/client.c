#define _POSIX_C_SOURCE 200809L
#include "sinty_matrix_ctl.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

int32_t sinty_matrix_ctl_open(const uint8_t *path)
{
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    const size_t length = strlen((const char *) path);
    if (length >= sizeof(address.sun_path))
        return -2;
    memcpy(address.sun_path, path, length + 1);

    const int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return -1;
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

void sinty_matrix_ctl_puts(const uint8_t *text)
{
    fputs((const char *) text, stdout);
}

void sinty_matrix_ctl_sleep(int32_t nanoseconds)
{
    const struct timespec time = { .tv_nsec = nanoseconds };
    nanosleep(&time, NULL);
}

int main(int argc, char **argv)
{
    const uint8_t *command = argc > 1 ? (const uint8_t *) argv[1] : NULL;
    const uint8_t *argument = argc > 2 ? (const uint8_t *) argv[2] : NULL;
    uint8_t incoming[64], pixels[1024];
    return sinty_matrix_ctl_run(command, argument, incoming, pixels);
}
