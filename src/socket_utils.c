/** @file socket_utils.c
 *  @brief POSIX TCP utilities that handle partial I/O and interrupted calls.
 */
#include "benchzero/socket_utils.h"

#include <errno.h>
#include <netdb.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/**
 * @brief Create and resolve either the listening or connecting side of a TCP socket.
 * @param host Numeric address or resolvable host name.
 * @param port TCP port in host byte order.
 * @param listening True to bind and listen; false to connect.
 * @param socket_out Receives the owned descriptor on success.
 * @return 0 on success, or -1 when validation, resolution, or setup fails.
 */
static int create_socket(const char *host, uint16_t port, bool listening, int *socket_out)
{
    struct addrinfo hints;
    struct addrinfo *addresses = NULL;
    struct addrinfo *address;
    char port_text[6];
    int status;

    if (host == NULL || socket_out == NULL) {
        return -1;
    }
    *socket_out = -1;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = listening ? AI_PASSIVE : 0;
    (void)snprintf(port_text, sizeof(port_text), "%u", (unsigned int)port);
    status = getaddrinfo(host, port_text, &hints, &addresses);
    if (status != 0) {
        return -1;
    }

    for (address = addresses; address != NULL; address = address->ai_next) {
        int fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (listening) {
            int enabled = 1;
            (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
            status = bind(fd, address->ai_addr, address->ai_addrlen);
            if (status == 0) {
                status = listen(fd, 8);
            }
        } else {
            status = connect(fd, address->ai_addr, address->ai_addrlen);
        }
        if (status == 0) {
            *socket_out = fd;
            break;
        }
        (void)close(fd);
    }
    freeaddrinfo(addresses);
    return *socket_out >= 0 ? 0 : -1;
}

int socket_listen(const char *host, uint16_t port, int *socket_out)
{
    return create_socket(host, port, true, socket_out);
}

int socket_accept_client(int listening_socket, int *client_socket_out)
{
    int fd;
    if (listening_socket < 0 || client_socket_out == NULL) {
        return -1;
    }
    do {
        fd = accept(listening_socket, NULL, NULL);
    } while (fd < 0 && errno == EINTR);
    *client_socket_out = fd;
    return fd >= 0 ? 0 : -1;
}

int socket_connect_to_host(const char *host, uint16_t port, int *socket_out)
{
    return create_socket(host, port, false, socket_out);
}

int socket_send_all(int socket_fd, const void *buffer, size_t length)
{
    const unsigned char *bytes = buffer;
    size_t sent = 0u;
    if (socket_fd < 0 || (buffer == NULL && length != 0u)) {
        return -1;
    }
    while (sent < length) {
        ssize_t count = send(socket_fd, bytes + sent, length - sent, 0);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return -1;
        }
        sent += (size_t)count;
    }
    return 0;
}

int socket_receive_line(int socket_fd, char *buffer, size_t capacity)
{
    size_t used = 0u;
    bool oversized = false;
    if (socket_fd < 0 || buffer == NULL || capacity < 2u) {
        return SOCKET_LINE_ERROR;
    }
    for (;;) {
        char character;
        ssize_t count = recv(socket_fd, &character, 1u, 0);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return SOCKET_LINE_ERROR;
        }
        if (count == 0) {
            return used == 0u ? SOCKET_LINE_CLOSED : SOCKET_LINE_ERROR;
        }
        if (character == '\n') {
            if (oversized) {
                buffer[0] = '\0';
                return SOCKET_LINE_TOO_LONG;
            }
            if (used > 0u && buffer[used - 1u] == '\r') {
                used--;
            }
            buffer[used] = '\0';
            return (int)used + 1;
        }
        if (used + 1u < capacity) {
            buffer[used++] = character;
        } else {
            oversized = true;
        }
    }
}

void socket_close(int socket_fd)
{
    if (socket_fd >= 0) {
        (void)close(socket_fd);
    }
}
