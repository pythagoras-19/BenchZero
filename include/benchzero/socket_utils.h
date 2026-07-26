#ifndef BENCHZERO_SOCKET_UTILS_H
#define BENCHZERO_SOCKET_UTILS_H

/** @file socket_utils.h
 *  @brief Small POSIX TCP wrapper with complete-send and line framing support.
 */

#include <stddef.h>
#include <stdint.h>

/** Special results returned by socket_receive_line(). */
enum {
    SOCKET_LINE_CLOSED = 0,    /**< Peer closed before starting another line. */
    SOCKET_LINE_ERROR = -1,    /**< Invalid input, socket error, or truncated line. */
    SOCKET_LINE_TOO_LONG = -2  /**< Line exceeded the destination capacity. */
};

/** Create a listening TCP socket bound to @p host and @p port. */
int socket_listen(const char *host, uint16_t port, int *socket_out);
/** Accept one client, retrying an interrupted system call. */
int socket_accept_client(int listening_socket, int *client_socket_out);
/** Connect a TCP socket to @p host and @p port. */
int socket_connect_to_host(const char *host, uint16_t port, int *socket_out);
/** Send exactly @p length bytes unless an error occurs. */
int socket_send_all(int socket_fd, const void *buffer, size_t length);
/**
 * Receive one newline-terminated line.
 *
 * CRLF and LF are accepted and the line ending is removed. Oversized input is
 * drained through its newline so the next call starts on a command boundary.
 *
 * @return A positive value for a complete line, or a SOCKET_LINE_* result.
 */
int socket_receive_line(int socket_fd, char *buffer, size_t capacity);
/** Close @p socket_fd when it is non-negative. */
void socket_close(int socket_fd);

#endif
