#include "benchzero/protocol.h"
#include "test_harness.h"

#include <stdio.h>
#include <string.h>

static void handle(DutState *dut, const char *command, char *response, ProtocolAction *action)
{
    EXPECT_EQUAL(0, protocol_handle_command(dut, command, response, BENCHZERO_MAX_LINE, action));
}

static void handshake_and_lifecycle_work(void)
{
    DutState dut;
    char response[BENCHZERO_MAX_LINE];
    ProtocolAction action;
    TEST_CASE("Protocol supports the complete nominal lifecycle");
    dut_initialize(&dut);
    handle(&dut, "HELLO", response, &action);
    EXPECT_STRING_EQUAL("HELLO BENCHZERO_DUT 1", response);
    EXPECT_EQUAL(PROTOCOL_CONTINUE, action);
    handle(&dut, "POWER_ON", response, &action);
    EXPECT_STRING_EQUAL("OK", response);
    handle(&dut, "SET_MODE ACTIVE", response, &action);
    EXPECT_STRING_EQUAL("OK", response);
    handle(&dut, "READ_VOLTAGE", response, &action);
    EXPECT_STRING_EQUAL("VOLTAGE 5.020", response);
    handle(&dut, "READ_TEMPERATURE", response, &action);
    EXPECT_STRING_EQUAL("TEMPERATURE 38.500", response);
    handle(&dut, "READ_STATUS", response, &action);
    EXPECT_STRING_EQUAL("STATUS 0x0000", response);
    handle(&dut, "RUN_SELF_TEST", response, &action);
    EXPECT_STRING_EQUAL("SELF_TEST PASS", response);
    handle(&dut, "POWER_OFF", response, &action);
    EXPECT_STRING_EQUAL("OK", response);
    handle(&dut, "QUIT", response, &action);
    EXPECT_STRING_EQUAL("BYE", response);
    EXPECT_EQUAL(PROTOCOL_QUIT, action);
}

static void invalid_commands_are_classified(void)
{
    DutState dut;
    char response[BENCHZERO_MAX_LINE];
    ProtocolAction action;
    TEST_CASE("Protocol classifies malformed and invalid commands");
    dut_initialize(&dut);
    handle(&dut, "", response, &action);
    EXPECT_STRING_EQUAL("ERROR INVALID_COMMAND", response);
    handle(&dut, "hello", response, &action);
    EXPECT_STRING_EQUAL("ERROR INVALID_COMMAND", response);
    handle(&dut, "POWER_ON extra", response, &action);
    EXPECT_STRING_EQUAL("ERROR INVALID_COMMAND", response);
    handle(&dut, "SET_MODE", response, &action);
    EXPECT_STRING_EQUAL("ERROR INVALID_COMMAND", response);
    handle(&dut, "SET_MODE FAULT", response, &action);
    EXPECT_STRING_EQUAL("ERROR INVALID_MODE", response);
    handle(&dut, "READ_VOLTAGE", response, &action);
    EXPECT_STRING_EQUAL("ERROR NOT_POWERED", response);
}

static void domain_failures_are_serialized(void)
{
    DutState dut;
    char response[BENCHZERO_MAX_LINE];
    ProtocolAction action;
    TEST_CASE("Protocol serializes domain failures and injected values");
    dut_initialize(&dut);
    handle(&dut, "POWER_ON", response, &action);
    handle(&dut, "POWER_ON", response, &action);
    EXPECT_STRING_EQUAL("ERROR ALREADY_POWERED", response);
    dut_set_fault(&dut, DUT_FAULT_SELF_TEST);
    handle(&dut, "RUN_SELF_TEST", response, &action);
    EXPECT_STRING_EQUAL("SELF_TEST FAIL", response);
    handle(&dut, "READ_STATUS", response, &action);
    EXPECT_STRING_EQUAL("STATUS 0x0008", response);
}

static void invalid_arguments_are_rejected(void)
{
    DutState dut;
    char response[BENCHZERO_MAX_LINE];
    ProtocolAction action;
    TEST_CASE("Protocol public API validates every required pointer and capacity");
    dut_initialize(&dut);
    EXPECT_EQUAL(-1, protocol_handle_command(NULL, "HELLO", response, sizeof(response), &action));
    EXPECT_EQUAL(-1, protocol_handle_command(&dut, NULL, response, sizeof(response), &action));
    EXPECT_EQUAL(-1, protocol_handle_command(&dut, "HELLO", NULL, sizeof(response), &action));
    EXPECT_EQUAL(-1, protocol_handle_command(&dut, "HELLO", response, 0u, &action));
    EXPECT_EQUAL(-1, protocol_handle_command(&dut, "HELLO", response, sizeof(response), NULL));
}

static void small_response_buffers_remain_terminated(void)
{
    DutState dut;
    char response[5];
    ProtocolAction action;
    TEST_CASE("Protocol truncates safely into small response buffers");
    dut_initialize(&dut);
    EXPECT_EQUAL(0, protocol_handle_command(&dut, "HELLO", response, sizeof(response), &action));
    EXPECT_EQUAL('\0', response[sizeof(response) - 1u]);
    EXPECT_STRING_EQUAL("HELL", response);
}

void run_protocol_tests(void)
{
    (void)printf("\nText protocol\n");
    handshake_and_lifecycle_work();
    invalid_commands_are_classified();
    domain_failures_are_serialized();
    invalid_arguments_are_rejected();
    small_response_buffers_remain_terminated();
}
