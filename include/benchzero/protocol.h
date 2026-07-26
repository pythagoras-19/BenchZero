#ifndef BENCHZERO_PROTOCOL_H
#define BENCHZERO_PROTOCOL_H

/** @file protocol.h
 *  @brief Newline-delimited BenchZero application protocol.
 */

#include "benchzero/dut.h"
#include <stdbool.h>
#include <stddef.h>

/** Maximum storage allocated for one command or response, including its terminator. */
#define BENCHZERO_MAX_LINE 256

/** Tells the server whether to keep processing the current connection. */
typedef enum {
    PROTOCOL_CONTINUE, /**< Wait for another command. */
    PROTOCOL_QUIT      /**< Send the current response and close the connection. */
} ProtocolAction;

/**
 * Parse and execute one command against @p dut.
 *
 * @param dut Mutable device state owned by the server session.
 * @param command Null-terminated command without CR/LF.
 * @param response Destination for the null-terminated protocol response.
 * @param response_capacity Size of @p response in bytes.
 * @param action_out Receives whether the connection should continue.
 * @return 0 when arguments were valid, or -1 for an invalid argument.
 */
int protocol_handle_command(DutState *dut, const char *command, char *response,
                            size_t response_capacity, ProtocolAction *action_out);

#endif
