/** @file protocol.c
 *  @brief Parser and dispatcher for the BenchZero version 1 text protocol.
 */
#include "benchzero/protocol.h"

#include <stdio.h>
#include <string.h>

/**
 * @brief Translate a domain result to its stable protocol reason token.
 * @param result DUT operation result.
 * @return Pointer to a static, null-terminated token.
 */
static const char *error_name(DutResult result)
{
    switch (result) {
    case DUT_ERROR_NOT_POWERED:
        return "NOT_POWERED";
    case DUT_ERROR_ALREADY_POWERED:
        return "ALREADY_POWERED";
    case DUT_ERROR_INVALID_MODE:
        return "INVALID_MODE";
    case DUT_ERROR_TIMEOUT:
        return "TIMEOUT";
    case DUT_ERROR_INVALID_ARGUMENT:
    case DUT_OK:
        return "INTERNAL";
    }
    return "INTERNAL";
}

/**
 * @brief Format a DUT result as either `OK` or `ERROR reason`.
 * @param response Caller-owned response buffer.
 * @param capacity Size of @p response in bytes.
 * @param result Result to serialize.
 */
static void write_result(char *response, size_t capacity, DutResult result)
{
    if (result == DUT_OK) {
        (void)snprintf(response, capacity, "OK");
    } else {
        (void)snprintf(response, capacity, "ERROR %s", error_name(result));
    }
}

int protocol_handle_command(DutState *dut, const char *command, char *response,
                            size_t response_capacity, ProtocolAction *action_out)
{
    DutResult result; // Store the result of DUT operations.

    // Validate input parameters.
    if (dut == NULL || 
        command == NULL || 
        response == NULL || 
        response_capacity == 0u || 
        action_out == NULL) {
        return -1;
    }

    *action_out = PROTOCOL_CONTINUE;

    if (strcmp(command, "HELLO") == 0) {
        (void)snprintf(response, response_capacity, "HELLO BENCHZERO_DUT 1");
    } else if (strcmp(command, "POWER_ON") == 0) {
        write_result(response, response_capacity, dut_power_on(dut));
    } else if (strcmp(command, "POWER_OFF") == 0) {
        write_result(response, response_capacity, dut_power_off(dut));
    } else if (strcmp(command, "SET_MODE STANDBY") == 0) {
        write_result(response, response_capacity, dut_set_mode(dut, DUT_MODE_STANDBY));
    } else if (strcmp(command, "SET_MODE ACTIVE") == 0) {
        write_result(response, response_capacity, dut_set_mode(dut, DUT_MODE_ACTIVE));
    } else if (strncmp(command, "SET_MODE ", 9u) == 0) {
        (void)snprintf(response, response_capacity, "ERROR INVALID_MODE");
    } else if (strcmp(command, "READ_VOLTAGE") == 0) {
        float value;
        result = dut_read_voltage(dut, &value);
        if (result == DUT_OK) {
            (void)snprintf(response, response_capacity, "VOLTAGE %.3f", (double)value);
        } else {
            write_result(response, response_capacity, result);
        }
    } else if (strcmp(command, "READ_TEMPERATURE") == 0) {
        float value;
        result = dut_read_temperature(dut, &value);
        if (result == DUT_OK) {
            (void)snprintf(response, response_capacity, "TEMPERATURE %.3f", (double)value);
        } else {
            write_result(response, response_capacity, result);
        }
    } else if (strcmp(command, "READ_STATUS") == 0) {
        uint16_t value;
        result = dut_read_status(dut, &value);
        if (result == DUT_OK) {
            (void)snprintf(response, response_capacity, "STATUS 0x%04X", (unsigned int)value);
        } else {
            write_result(response, response_capacity, result);
        }
    } else if (strcmp(command, "RUN_SELF_TEST") == 0) {
        bool passed;
        result = dut_run_self_test(dut, &passed);
        if (result == DUT_OK) {
            (void)snprintf(response, response_capacity, "SELF_TEST %s",
                           passed ? "PASS" : "FAIL");
        } else {
            write_result(response, response_capacity, result);
        }
    } else if (strcmp(command, "QUIT") == 0) {
        (void)snprintf(response, response_capacity, "BYE");
        *action_out = PROTOCOL_QUIT;
    } else {
        (void)snprintf(response, response_capacity, "ERROR INVALID_COMMAND");
    }
    return 0;
}
