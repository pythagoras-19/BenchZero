/** @file dut_main.c
 *  @brief Command-line entry point and single-client-at-a-time DUT server.
 */
#include "benchzero/dut.h"
#include "benchzero/protocol.h"
#include "benchzero/socket_utils.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Print the DUT simulator command-line synopsis.
 * @param stream Output stream, normally stdout or stderr.
 */
static void usage(FILE *stream)
{
    (void)fprintf(stream,
                  "Usage: dut_simulator [--host <address>] [--port <port>]\n"
                  "                     [--fault <name>] [--debug] [--help]\n");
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
 * @brief Parse configuration and run the single-threaded DUT accept loop.
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument vector.
 * @return 0 for help, 1 for a server runtime failure, or 3 for invalid configuration.
 *
 * A fresh ::DutState is created for each accepted connection. Under normal
 * operation this function runs until the process receives an external signal.
 */
static int entry(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    uint16_t port = 9000u;
    DutFault fault = DUT_FAULT_NONE;
    bool debug = false;
    int listening_socket = -1;
    int index;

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
        } else if (strcmp(argv[index], "--fault") == 0) {
            if (!dut_fault_from_string(argv[++index], &fault)) {
                (void)fprintf(stderr, "Invalid fault: %s\n", argv[index]);
                return 3;
            }
        } else {
            usage(stderr);
            return 3;
        }
    }

    if (socket_listen(host, port, &listening_socket) != 0) {
        (void)fprintf(stderr, "Unable to listen on %s:%u\n", host, (unsigned int)port);
        return EXIT_FAILURE;
    }
    (void)printf("BenchZero DUT simulator\nListening on %s:%u\n", host, (unsigned int)port);
    (void)fflush(stdout);

    for (;;) {
        int client_socket = -1;
        DutState dut;
        bool done = false;
        dut_initialize(&dut);
        dut_set_fault(&dut, fault);
        (void)printf("Waiting for tester...\n");
        (void)fflush(stdout);
        if (socket_accept_client(listening_socket, &client_socket) != 0) {
            (void)fprintf(stderr, "Unable to accept tester\n");
            socket_close(listening_socket);
            return EXIT_FAILURE;
        }
        while (!done) {
            char command[BENCHZERO_MAX_LINE];
            char response[BENCHZERO_MAX_LINE];
            ProtocolAction action;
            int received = socket_receive_line(client_socket, command, sizeof(command));
            if (received == SOCKET_LINE_CLOSED || received == SOCKET_LINE_ERROR) {
                break;
            }
            if (received == SOCKET_LINE_TOO_LONG) {
                (void)snprintf(response, sizeof(response), "ERROR COMMAND_TOO_LONG");
                action = PROTOCOL_CONTINUE;
            } else {
                (void)protocol_handle_command(&dut, command, response, sizeof(response), &action);
                if (debug) {
                    (void)fprintf(stderr, "command=\"%s\" response=\"%s\"\n", command, response);
                }
            }
            if (socket_send_all(client_socket, response, strlen(response)) != 0 ||
                socket_send_all(client_socket, "\n", 1u) != 0) {
                break;
            }
            done = action == PROTOCOL_QUIT;
        }
        socket_close(client_socket);
    }
}

/**
 * @brief Process entry point for `dut_simulator`.
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument vector.
 * @return Exit code returned by the simulator service.
 */
int main(int argc, char **argv)
{
    return entry(argc, argv);
}
