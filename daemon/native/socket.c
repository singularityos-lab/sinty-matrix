#define _GNU_SOURCE
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <unistd.h>

static struct pollfd descriptors[18];
static uint8_t input[256];

int32_t sinty_matrix_socket_open(const uint8_t *directory, const uint8_t *path,
    uint32_t group, bool group_known, uint32_t mode, int32_t backlog)
{
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    const char *socket_path = (const char *) path;
    const size_t length = strlen(socket_path);
    if (length >= sizeof(address.sun_path))
        return -2;

    mkdir((const char *) directory, 0755);
    unlink(socket_path);
    const int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return -1;

    memcpy(address.sun_path, socket_path, length + 1);
    if (bind(fd, (const struct sockaddr *) &address, sizeof(address)) < 0) {
        close(fd);
        return -2;
    }
    if (group_known) {
        const int owner = chown(socket_path, 0, group);
        (void) owner;
    }
    chmod(socket_path, mode);
    if (listen(fd, backlog) < 0) {
        close(fd);
        return -3;
    }
    return fd;
}

int32_t sinty_matrix_socket_poll(int32_t listener, int32_t serial, size_t clients,
    bool accepting, int32_t timeout)
{
    descriptors[0] = (struct pollfd) { .fd = listener, .events = accepting ? POLLIN : 0 };
    descriptors[1] = (struct pollfd) { .fd = serial, .events = POLLIN };
    return poll(descriptors, clients + 2, timeout);
}

bool sinty_matrix_socket_ready(size_t index)
{
    return descriptors[index].revents != 0;
}

int32_t sinty_matrix_socket_fd(size_t index)
{
    return descriptors[index].fd;
}

bool sinty_matrix_socket_accept(int32_t listener, size_t index)
{
    const int fd = accept4(listener, NULL, NULL, SOCK_CLOEXEC);
    if (fd < 0)
        return false;
    descriptors[index] = (struct pollfd) { .fd = fd, .events = POLLIN };
    return true;
}

void sinty_matrix_socket_drop(size_t index, size_t tail)
{
    close(descriptors[index].fd);
    descriptors[index] = descriptors[tail];
}

uint8_t *sinty_matrix_socket_input(void)
{
    return input;
}

int32_t sinty_matrix_socket_receive(int32_t fd)
{
    return (int32_t) recv(fd, input, sizeof(input), 0);
}

void sinty_matrix_socket_reply(int32_t fd, uint8_t kind, const uint8_t *payload, size_t count)
{
    struct iovec pieces[] = { { &kind, 1 }, { (void *) payload, count } };
    const struct msghdr message = { .msg_iov = pieces, .msg_iovlen = 2 };
    sendmsg(fd, &message, MSG_NOSIGNAL);
}
