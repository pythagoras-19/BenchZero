#include "benchzero/dut.h"
#include "test_harness.h"

#include <stdio.h>
#include <string.h>

static void initialization_is_nominal(void)
{
    DutState dut;
    TEST_CASE("DUT initialization is deterministic");
    memset(&dut, 0xff, sizeof(dut));
    dut_initialize(&dut);
    EXPECT_EQUAL(DUT_MODE_OFF, dut.mode);
    EXPECT_EQUAL(DUT_FAULT_NONE, dut.fault);
    EXPECT_FALSE(dut.powered_on);
    EXPECT_NEAR(5.020, dut.supply_voltage, 0.001);
    EXPECT_NEAR(38.500, dut.temperature_c, 0.001);
    EXPECT_EQUAL(0, dut.status_register);
    EXPECT_EQUAL(0, dut.command_count);
    dut_initialize(NULL);
}

static void power_and_mode_rules_are_enforced(void)
{
    DutState dut;
    TEST_CASE("DUT power and mode transition rules");
    dut_initialize(&dut);
    EXPECT_EQUAL(DUT_ERROR_NOT_POWERED, dut_set_mode(&dut, DUT_MODE_ACTIVE));
    EXPECT_EQUAL(DUT_OK, dut_power_on(&dut));
    EXPECT_TRUE(dut.powered_on);
    EXPECT_EQUAL(DUT_MODE_STANDBY, dut.mode);
    EXPECT_EQUAL(DUT_ERROR_ALREADY_POWERED, dut_power_on(&dut));
    EXPECT_EQUAL(DUT_OK, dut_set_mode(&dut, DUT_MODE_ACTIVE));
    EXPECT_EQUAL(DUT_MODE_ACTIVE, dut.mode);
    EXPECT_EQUAL(DUT_ERROR_INVALID_MODE, dut_set_mode(&dut, DUT_MODE_FAULT));
    EXPECT_EQUAL(DUT_OK, dut_power_off(&dut));
    EXPECT_FALSE(dut.powered_on);
    EXPECT_EQUAL(DUT_MODE_OFF, dut.mode);
    EXPECT_EQUAL(0, dut.command_count);
}

static void reads_validate_state_and_outputs(void)
{
    DutState dut;
    float value;
    uint16_t status;
    bool passed;
    TEST_CASE("DUT reads validate state and output pointers");
    dut_initialize(&dut);
    EXPECT_EQUAL(DUT_ERROR_NOT_POWERED, dut_read_voltage(&dut, &value));
    EXPECT_EQUAL(DUT_ERROR_NOT_POWERED, dut_read_temperature(&dut, &value));
    EXPECT_EQUAL(DUT_ERROR_NOT_POWERED, dut_read_status(&dut, &status));
    EXPECT_EQUAL(DUT_ERROR_NOT_POWERED, dut_run_self_test(&dut, &passed));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_read_voltage(&dut, NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_read_temperature(&dut, NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_read_status(&dut, NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_run_self_test(&dut, NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_power_on(NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_power_off(NULL));
    EXPECT_EQUAL(DUT_ERROR_INVALID_ARGUMENT, dut_set_mode(NULL, DUT_MODE_ACTIVE));
}

static void every_fault_has_expected_behavior(void)
{
    static const struct {
        DutFault fault;
        float voltage;
        float temperature;
        uint16_t status;
        bool self_test;
    } cases[] = {
        {DUT_FAULT_NONE, 5.020f, 38.500f, 0u, true},
        {DUT_FAULT_UNDERVOLTAGE, 4.100f, 38.500f, DUT_STATUS_UNDERVOLTAGE, true},
        {DUT_FAULT_OVERVOLTAGE, 5.900f, 38.500f, DUT_STATUS_OVERVOLTAGE, true},
        {DUT_FAULT_OVERTEMPERATURE, 5.020f, 105.000f, DUT_STATUS_OVERTEMPERATURE, true},
        {DUT_FAULT_SELF_TEST, 5.020f, 38.500f, DUT_STATUS_SELF_TEST_FAILED, false},
        {DUT_FAULT_STUCK_STATUS_BIT, 5.020f, 38.500f, DUT_STATUS_UNDERVOLTAGE, true},
    };
    size_t index;
    TEST_CASE("Every non-timeout fault produces deterministic readings");
    for (index = 0u; index < sizeof(cases) / sizeof(cases[0]); index++) {
        DutState dut;
        bool passed;
        dut_initialize(&dut);
        dut_set_fault(&dut, cases[index].fault);
        EXPECT_NEAR(cases[index].voltage, dut.supply_voltage, 0.001);
        EXPECT_NEAR(cases[index].temperature, dut.temperature_c, 0.001);
        EXPECT_EQUAL(cases[index].status, dut.status_register);
        EXPECT_EQUAL(DUT_OK, dut_power_on(&dut));
        EXPECT_EQUAL(DUT_OK, dut_run_self_test(&dut, &passed));
        EXPECT_EQUAL(cases[index].self_test, passed);
    }
}

static void timeout_fault_is_predictable(void)
{
    DutState dut;
    float voltage;
    TEST_CASE("Intermittent timeout occurs on each third counted command");
    dut_initialize(&dut);
    dut_set_fault(&dut, DUT_FAULT_INTERMITTENT_TIMEOUT);
    EXPECT_EQUAL(DUT_OK, dut_power_on(&dut));
    EXPECT_EQUAL(DUT_OK, dut_set_mode(&dut, DUT_MODE_ACTIVE));
    EXPECT_EQUAL(DUT_ERROR_TIMEOUT, dut_read_voltage(&dut, &voltage));
    EXPECT_EQUAL(DUT_OK, dut_read_voltage(&dut, &voltage));
}

static void fault_names_are_strict(void)
{
    static const char *const names[] = {"none",          "undervoltage", "overvoltage",
                                        "overtemperature", "self-test",    "stuck-status-bit",
                                        "intermittent-timeout"};
    size_t index;
    TEST_CASE("Fault names parse exactly and reject invalid input");
    for (index = 0u; index < sizeof(names) / sizeof(names[0]); index++) {
        DutFault fault = DUT_FAULT_NONE;
        EXPECT_TRUE(dut_fault_from_string(names[index], &fault));
        EXPECT_EQUAL(index, fault);
    }
    EXPECT_FALSE(dut_fault_from_string("OVERVOLTAGE", &(DutFault){0}));
    EXPECT_FALSE(dut_fault_from_string("unknown", &(DutFault){0}));
    EXPECT_FALSE(dut_fault_from_string(NULL, &(DutFault){0}));
    EXPECT_FALSE(dut_fault_from_string("none", NULL));
}

void run_dut_tests(void)
{
    (void)printf("\nDUT state machine\n");
    initialization_is_nominal();
    power_and_mode_rules_are_enforced();
    reads_validate_state_and_outputs();
    every_fault_has_expected_behavior();
    timeout_fault_is_predictable();
    fault_names_are_strict();
}
