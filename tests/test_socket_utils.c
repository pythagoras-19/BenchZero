#include "benchzero/socket_utils.h"
#include "test_harness.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static bool make_pair(int sockets[2])
{
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        EXPECT_TRUE(false);
        return false;
    }
    return true;
}

static void complete_send_transfers_all_bytes(void)
{
    int sockets[2];
    char received[64] = {0};
    const char payload[] = "BenchZero transport";
    TEST_CASE("socket_send_all transfers the complete buffer");
    if (!make_pair(sockets)) {
        return;
    }
    EXPECT_EQUAL(0, socket_send_all(sockets[0], payload, sizeof(payload)));
    EXPECT_EQUAL(sizeof(payload), recv(sockets[1], received, sizeof(received), 0));
    EXPECT_STRING_EQUAL(payload, received);
    socket_close(sockets[0]);
    socket_close(sockets[1]);
}

static void line_reader_handles_lf_and_crlf(void)
{
    int sockets[2];
    char line[32];
    TEST_CASE("socket_receive_line accepts LF and CRLF framing");
    if (!make_pair(sockets)) {
        return;
    }
    EXPECT_EQUAL(0, socket_send_all(sockets[0], "first\nsecond\r\n", 14u));
    EXPECT_TRUE(socket_receive_line(sockets[1], line, sizeof(line)) > 0);
    EXPECT_STRING_EQUAL("first", line);
    EXPECT_TRUE(socket_receive_line(sockets[1], line, sizeof(line)) > 0);
    EXPECT_STRING_EQUAL("second", line);
    socket_close(sockets[0]);
    socket_close(sockets[1]);
}

static void oversized_lines_are_drained(void)
{
    int sockets[2];
    char line[8];
    TEST_CASE("Oversized lines are rejected and drained to the next boundary");
    if (!make_pair(sockets)) {
        return;
    }
    EXPECT_EQUAL(0, socket_send_all(sockets[0], "this-is-too-long\nOK\n", 20u));
    EXPECT_EQUAL(SOCKET_LINE_TOO_LONG, socket_receive_line(sockets[1], line, sizeof(line)));
    EXPECT_TRUE(socket_receive_line(sockets[1], line, sizeof(line)) > 0);
    EXPECT_STRING_EQUAL("OK", line);
    socket_close(sockets[0]);
    socket_close(sockets[1]);
}

static void closure_and_partial_lines_are_distinguished(void)
{
    int sockets[2];
    char line[16];
    TEST_CASE("Orderly closure differs from a truncated line");
    if (!make_pair(sockets)) {
        return;
    }
    socket_close(sockets[0]);
    EXPECT_EQUAL(SOCKET_LINE_CLOSED, socket_receive_line(sockets[1], line, sizeof(line)));
    socket_close(sockets[1]);

    if (!make_pair(sockets)) {
        return;
    }
    EXPECT_EQUAL(0, socket_send_all(sockets[0], "partial", 7u));
    socket_close(sockets[0]);
    EXPECT_EQUAL(SOCKET_LINE_ERROR, socket_receive_line(sockets[1], line, sizeof(line)));
    socket_close(sockets[1]);
}

static void invalid_arguments_fail_cleanly(void)
{
    char line[8];
    int socket_out;
    TEST_CASE("Socket helpers reject invalid arguments");
    EXPECT_EQUAL(-1, socket_listen(NULL, 9000u, &socket_out));
    EXPECT_EQUAL(-1, socket_listen("127.0.0.1", 9000u, NULL));
    EXPECT_EQUAL(-1, socket_connect_to_host(NULL, 9000u, &socket_out));
    EXPECT_EQUAL(-1, socket_accept_client(-1, &socket_out));
    EXPECT_EQUAL(-1, socket_accept_client(0, NULL));
    EXPECT_EQUAL(-1, socket_send_all(-1, "x", 1u));
    EXPECT_EQUAL(-1, socket_send_all(0, NULL, 1u));
    EXPECT_EQUAL(SOCKET_LINE_ERROR, socket_receive_line(-1, line, sizeof(line)));
    EXPECT_EQUAL(SOCKET_LINE_ERROR, socket_receive_line(0, NULL, sizeof(line)));
    EXPECT_EQUAL(SOCKET_LINE_ERROR, socket_receive_line(0, line, 1u));
    socket_close(-1);
}

void run_socket_tests(void)
{
    (void)printf("\nSocket framing and transport\n");
    complete_send_transfers_all_bytes();
    line_reader_handles_lf_and_crlf();
    oversized_lines_are_drained();
    closure_and_partial_lines_are_distinguished();
    invalid_arguments_fail_cleanly();
}
