/** @file tester_main.c
 *  @brief Command-line automatic test sequence and protocol client.
 */
#include "benchzero/socket_utils.h"
#include "benchzero/test_report.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Maximum storage for one tester-side protocol response, including its terminator. */
#define RESPONSE_CAPACITY 256

/**
 * @brief Print the automatic tester command-line synopsis.
 * @param stream Output stream, normally stdout or stderr.
 */
static void usage(FILE *stream)
{
    (void)fprintf(stream,
                  "Usage: benchzero_tester [--host <address>] [--port <port>]\n"
                  "                        [--debug] [--help]\n");
}

/**
 * @brief Parse and range-check a TCP port supplied on the command line.
 * @param text Null-terminated decimal text.
 * @param port_out Receives a value from 1 through 65535 on success.
 * @return True when the entire string is a valid nonzero TCP port.
 */
static bool parse_port(const char *text, uint16_t *port_out)
{
    char *end = NULL;
    unsigned long value;
    errno = 0;
    value = strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value == 0ul || value > 65535ul) {
        return false;
    }
    *port_out = (uint16_t)value;
    return true;
}

/**
 * @brief Send one command and receive its complete newline-delimited response.
 * @param socket_fd Connected tester socket.
 * @param command Command text without its newline.
 * @param response Caller-owned destination for response text.
 * @param capacity Size of @p response in bytes.
 * @param debug Whether to log request and response text to stderr.
 * @return True when both send and receive complete successfully.
 */
static bool exchange(int socket_fd, const char *command, char *response, size_t capacity,
                     bool debug)
{
    if (debug) {
        (void)fprintf(stderr, "send: %s\n", command);
    }
    if (socket_send_all(socket_fd, command, strlen(command)) != 0 ||
        socket_send_all(socket_fd, "\n", 1u) != 0 ||
        socket_receive_line(socket_fd, response, capacity) <= 0) {
        return false;
    }
    if (debug) {
        (void)fprintf(stderr, "recv: %s\n", response);
    }
    return true;
}

/**
 * @brief Parse a prefixed floating-point protocol response with no trailing data.
 * @param response Complete response line.
 * @param prefix Required response prefix, including any separating space.
 * @param value_out Receives the parsed number on success.
 * @return True when prefix and numeric payload are valid.
 */
static bool parse_double_response(const char *response, const char *prefix, double *value_out)
{
    char trailing;
    size_t prefix_length = strlen(prefix);
    return strncmp(response, prefix, prefix_length) == 0 &&
           sscanf(response + prefix_length, "%lf %c", value_out, &trailing) == 1;
}

/**
 * @brief Parse the hexadecimal payload of a `STATUS` response.
 * @param response Complete response line.
 * @param value_out Receives the 16-bit register on success.
 * @return True when the response has the exact expected form and range.
 */
static bool parse_status_response(const char *response, uint16_t *value_out)
{
    unsigned int value;
    char trailing;
    if (sscanf(response, "STATUS 0x%x %c", &value, &trailing) != 1 || value > 0xffffu) {
        return false;
    }
    *value_out = (uint16_t)value;
    return true;
}

/**
 * @brief Append a named execution error while intentionally ignoring capacity failure.
 * @param session Test session being assembled.
 * @param name Display name for the unavailable operation.
 */
static void add_error(TestSession *session, const char *name)
{
    (void)test_session_add_step(session, name, TEST_RESULT_ERROR);
}

/**
 * @brief Execute the complete automatic test sequence.
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument vector.
 * @return 0 for pass, 1 for a detected failure, 2 for an execution error, or
 * 3 for invalid command-line configuration.
 */
int main(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    uint16_t port = 9000u;
    bool debug = false;
    int socket_fd = -1;
    int index;
    char response[RESPONSE_CAPACITY];
    TestSession session;

    for (index = 1; index < argc; index++) {
        if (strcmp(argv[index], "--help") == 0) {
            usage(stdout);
            return EXIT_SUCCESS;
        }
        if (strcmp(argv[index], "--debug") == 0) {
            debug = true;
            continue;
        }
        if (index + 1 >= argc) {
            usage(stderr);
            return 3;
        }
        if (strcmp(argv[index], "--host") == 0) {
            host = argv[++index];
        } else if (strcmp(argv[index], "--port") == 0) {
            if (!parse_port(argv[++index], &port)) {
                (void)fprintf(stderr, "Invalid port\n");
                return 3;
            }
        } else {
            usage(stderr);
            return 3;
        }
    }

    test_session_initialize(&session);
    if (socket_connect_to_host(host, port, &socket_fd) != 0) {
        add_error(&session, "Connected to DUT");
        test_report_print(&session, stdout);
        return 2;
    }
    (void)test_session_add_step(&session, "Connected to DUT", TEST_RESULT_PASS);

    if (!exchange(socket_fd, "HELLO", response, sizeof(response), debug) ||
        strcmp(response, "HELLO BENCHZERO_DUT 1") != 0) {
        add_error(&session, "Protocol handshake");
        goto finish;
    }
    if (!exchange(socket_fd, "POWER_ON", response, sizeof(response), debug)) {
        add_error(&session, "DUT powered on");
        goto finish;
    }
    (void)test_session_add_step(&session, "DUT powered on",
                                strcmp(response, "OK") == 0 ? TEST_RESULT_PASS : TEST_RESULT_ERROR);
    if (strcmp(response, "OK") != 0) {
        goto finish;
    }
    if (!exchange(socket_fd, "SET_MODE ACTIVE", response, sizeof(response), debug) ||
        strcmp(response, "OK") != 0) {
        add_error(&session, "DUT active mode");
        goto finish;
    }

    if (exchange(socket_fd, "READ_VOLTAGE", response, sizeof(response), debug)) {
        double voltage;
        if (parse_double_response(response, "VOLTAGE ", &voltage)) {
            (void)test_session_add_measurement(&session, "Supply voltage", voltage, 4.750, 5.250,
                                               "V");
        } else {
            add_error(&session, "Supply voltage");
        }
    } else {
        add_error(&session, "Supply voltage");
    }

    if (exchange(socket_fd, "READ_TEMPERATURE", response, sizeof(response), debug)) {
        double temperature;
        if (parse_double_response(response, "TEMPERATURE ", &temperature)) {
            (void)test_session_add_measurement(&session, "Temperature", temperature, -20.000,
                                               80.000, "C");
        } else {
            add_error(&session, "Temperature");
        }
    } else {
        add_error(&session, "Temperature");
    }

    if (exchange(socket_fd, "READ_STATUS", response, sizeof(response), debug)) {
        uint16_t status;
        if (parse_status_response(response, &status)) {
            (void)test_session_add_status(&session, "Status register", status, 0x000fu);
        } else {
            add_error(&session, "Status register");
        }
    } else {
        add_error(&session, "Status register");
    }

    if (exchange(socket_fd, "RUN_SELF_TEST", response, sizeof(response), debug)) {
        TestResult result = TEST_RESULT_ERROR;
        if (strcmp(response, "SELF_TEST PASS") == 0) {
            result = TEST_RESULT_PASS;
        } else if (strcmp(response, "SELF_TEST FAIL") == 0) {
            result = TEST_RESULT_FAIL;
        }
        (void)test_session_add_step(&session, "Built-in self-test", result);
    } else {
        add_error(&session, "Built-in self-test");
    }

finish:
    (void)exchange(socket_fd, "POWER_OFF", response, sizeof(response), debug);
    (void)exchange(socket_fd, "QUIT", response, sizeof(response), debug);
    socket_close(socket_fd);
    test_report_print(&session, stdout);
    if (test_session_final_result(&session) == TEST_RESULT_PASS) {
        return 0;
    }
    return test_session_final_result(&session) == TEST_RESULT_FAIL ? 1 : 2;
}
