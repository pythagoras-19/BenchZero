/** @file dut.c
 *  @brief Implementation of DUT state transitions and fault behavior.
 */
#include "benchzero/dut.h"

#include <string.h>

/**
 * @brief Reset nominal readings and apply the selected deterministic fault.
 * @param dut Device whose measurement and status fields are updated.
 */
static void apply_fault(DutState *dut)
{
    dut->supply_voltage = 5.020f;
    dut->temperature_c = 38.500f;
    dut->status_register = 0u;

    switch (dut->fault) {
    case DUT_FAULT_UNDERVOLTAGE:
        dut->supply_voltage = 4.100f;
        dut->status_register |= DUT_STATUS_UNDERVOLTAGE;
        break;
    case DUT_FAULT_OVERVOLTAGE:
        dut->supply_voltage = 5.900f;
        dut->status_register |= DUT_STATUS_OVERVOLTAGE;
        break;
    case DUT_FAULT_OVERTEMPERATURE:
        dut->temperature_c = 105.000f;
        dut->status_register |= DUT_STATUS_OVERTEMPERATURE;
        break;
    case DUT_FAULT_SELF_TEST:
        dut->status_register |= DUT_STATUS_SELF_TEST_FAILED;
        break;
    case DUT_FAULT_STUCK_STATUS_BIT:
        dut->status_register |= DUT_STATUS_UNDERVOLTAGE;
        break;
    case DUT_FAULT_NONE:
    case DUT_FAULT_INTERMITTENT_TIMEOUT:
        break;
    }
}

/**
 * @brief Validate a device operation and advance its deterministic command count.
 * @param dut Device receiving the operation.
 * @return ::DUT_OK, ::DUT_ERROR_INVALID_ARGUMENT, or an injected timeout.
 */
static DutResult begin_command(DutState *dut)
{
    if (dut == NULL) {
        return DUT_ERROR_INVALID_ARGUMENT;
    }
    dut->command_count++;
    if (dut->fault == DUT_FAULT_INTERMITTENT_TIMEOUT && (dut->command_count % 3u) == 0u) {
        return DUT_ERROR_TIMEOUT;
    }
    return DUT_OK;
}

void dut_initialize(DutState *dut)
{
    if (dut == NULL) {
        return;
    }
    memset(dut, 0, sizeof(*dut));
    dut->mode = DUT_MODE_OFF;
    apply_fault(dut);
}

void dut_set_fault(DutState *dut, DutFault fault)
{
    if (dut == NULL) {
        return;
    }
    dut->fault = fault;
    apply_fault(dut);
}

DutResult dut_power_on(DutState *dut)
{
    DutResult result = begin_command(dut);
    if (result != DUT_OK) {
        return result;
    }
    if (dut->powered_on) {
        return DUT_ERROR_ALREADY_POWERED;
    }
    dut->powered_on = true;
    dut->mode = DUT_MODE_STANDBY;
    apply_fault(dut);
    return DUT_OK;
}

DutResult dut_power_off(DutState *dut)
{
    if (dut == NULL) {
        return DUT_ERROR_INVALID_ARGUMENT;
    }
    dut->powered_on = false;
    dut->mode = DUT_MODE_OFF;
    dut->command_count = 0u;
    return DUT_OK;
}

DutResult dut_set_mode(DutState *dut, DutMode mode)
{
    DutResult result = begin_command(dut);
    if (result != DUT_OK) {
        return result;
    }
    if (!dut->powered_on) {
        return DUT_ERROR_NOT_POWERED;
    }
    if (mode != DUT_MODE_STANDBY && mode != DUT_MODE_ACTIVE) {
        return DUT_ERROR_INVALID_MODE;
    }
    dut->mode = mode;
    return DUT_OK;
}

/**
 * @brief Perform validation shared by all powered measurement operations.
 * @param dut Device being read.
 * @param output Required caller-owned output pointer.
 * @return ::DUT_OK when the output is valid and the device is powered, otherwise
 * a specific domain error or injected timeout.
 */
static DutResult validate_read(DutState *dut, const void *output)
{
    DutResult result;
    if (output == NULL) {
        return DUT_ERROR_INVALID_ARGUMENT;
    }
    result = begin_command(dut);
    if (result != DUT_OK) {
        return result;
    }
    return dut->powered_on ? DUT_OK : DUT_ERROR_NOT_POWERED;
}

DutResult dut_read_voltage(DutState *dut, float *voltage_out)
{
    DutResult result = validate_read(dut, voltage_out);
    if (result == DUT_OK) {
        *voltage_out = dut->supply_voltage;
    }
    return result;
}

DutResult dut_read_temperature(DutState *dut, float *temperature_out)
{
    DutResult result = validate_read(dut, temperature_out);
    if (result == DUT_OK) {
        *temperature_out = dut->temperature_c;
    }
    return result;
}

DutResult dut_read_status(DutState *dut, uint16_t *status_out)
{
    DutResult result = validate_read(dut, status_out);
    if (result == DUT_OK) {
        *status_out = dut->status_register;
    }
    return result;
}

DutResult dut_run_self_test(DutState *dut, bool *passed_out)
{
    DutResult result = validate_read(dut, passed_out);
    if (result == DUT_OK) {
        *passed_out = dut->fault != DUT_FAULT_SELF_TEST;
    }
    return result;
}

bool dut_fault_from_string(const char *text, DutFault *fault_out)
{
    static const char *const names[] = {
        "none", "undervoltage", "overvoltage", "overtemperature",
        "self-test", "stuck-status-bit", "intermittent-timeout"
    };
    size_t index;
    if (text == NULL || fault_out == NULL) {
        return false;
    }
    for (index = 0u; index < sizeof(names) / sizeof(names[0]); index++) {
        if (strcmp(text, names[index]) == 0) {
            *fault_out = (DutFault)index;
            return true;
        }
    }
    return false;
}
