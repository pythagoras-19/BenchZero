#ifndef BENCHZERO_DUT_H
#define BENCHZERO_DUT_H

/**
 * @file dut.h
 * @brief Stateful model of the simulated device under test.
 *
 * This module owns no dynamic memory. Callers allocate a ::DutState, initialize
 * it with dut_initialize(), and then operate on it through this API.
 */

#include <stdbool.h>
#include <stdint.h>

/** Operating state of the simulated DUT. */
typedef enum {
    DUT_MODE_OFF,      /**< Power is removed and measurements are unavailable. */
    DUT_MODE_STANDBY,  /**< Powered, but not yet in its normal operating mode. */
    DUT_MODE_ACTIVE,   /**< Powered and ready for normal measurements. */
    DUT_MODE_FAULT     /**< Reserved state for severe device failures. */
} DutMode;

/** Deterministic fault selected when the simulator is launched. */
typedef enum {
    DUT_FAULT_NONE,                  /**< Nominal device behavior. */
    DUT_FAULT_UNDERVOLTAGE,          /**< Low supply and undervoltage status bit. */
    DUT_FAULT_OVERVOLTAGE,           /**< High supply and overvoltage status bit. */
    DUT_FAULT_OVERTEMPERATURE,       /**< High temperature and temperature status bit. */
    DUT_FAULT_SELF_TEST,             /**< Built-in self-test reports failure. */
    DUT_FAULT_STUCK_STATUS_BIT,      /**< A disallowed status bit remains asserted. */
    DUT_FAULT_INTERMITTENT_TIMEOUT   /**< Every third counted operation times out. */
} DutFault;

/** Bits exposed by the DUT's 16-bit status register. */
enum {
    DUT_STATUS_UNDERVOLTAGE = 1u << 0,       /**< Supply is below its valid range. */
    DUT_STATUS_OVERVOLTAGE = 1u << 1,        /**< Supply is above its valid range. */
    DUT_STATUS_OVERTEMPERATURE = 1u << 2,    /**< Temperature exceeds its limit. */
    DUT_STATUS_SELF_TEST_FAILED = 1u << 3    /**< Built-in self-test failed. */
};

/** Result code returned by DUT operations. */
typedef enum {
    DUT_OK = 0,                    /**< Operation completed successfully. */
    DUT_ERROR_INVALID_ARGUMENT,    /**< A required pointer or value was invalid. */
    DUT_ERROR_NOT_POWERED,         /**< Operation requires power to be on. */
    DUT_ERROR_ALREADY_POWERED,     /**< Power-on was requested while already powered. */
    DUT_ERROR_INVALID_MODE,        /**< Requested mode transition is not permitted. */
    DUT_ERROR_TIMEOUT              /**< Injected operation timeout. */
} DutResult;

/**
 * Complete in-memory state of one simulated DUT.
 *
 * The simulator creates a fresh instance for each client connection. Fields are
 * public to keep this teaching project easy to inspect; applications should
 * still prefer the functions below for state transitions and measurements.
 */
typedef struct {
    DutMode mode;               /**< Current operating mode. */
    DutFault fault;             /**< Selected deterministic fault. */
    bool powered_on;            /**< Whether power is applied. */
    float supply_voltage;       /**< Present simulated supply voltage in volts. */
    float temperature_c;        /**< Present simulated temperature in Celsius. */
    uint16_t status_register;   /**< Current device status bits. */
    uint32_t command_count;     /**< Count used by deterministic timeout injection. */
} DutState;

/** Initialize @p dut to a powered-off, nominal state. A null pointer is ignored. */
void dut_initialize(DutState *dut);
/** Apply @p fault and immediately update its associated measurements and bits. */
void dut_set_fault(DutState *dut, DutFault fault);
/** Power on the DUT and enter ::DUT_MODE_STANDBY. */
DutResult dut_power_on(DutState *dut);
/** Power off the DUT, enter ::DUT_MODE_OFF, and clear the command counter. */
DutResult dut_power_off(DutState *dut);
/** Set a powered DUT to standby or active mode. */
DutResult dut_set_mode(DutState *dut, DutMode mode);
/** Read supply voltage into @p voltage_out. */
DutResult dut_read_voltage(DutState *dut, float *voltage_out);
/** Read temperature into @p temperature_out. */
DutResult dut_read_temperature(DutState *dut, float *temperature_out);
/** Read the status register into @p status_out. */
DutResult dut_read_status(DutState *dut, uint16_t *status_out);
/** Run built-in self-test and write its Boolean outcome to @p passed_out. */
DutResult dut_run_self_test(DutState *dut, bool *passed_out);
/** Parse a CLI fault name, returning true and writing @p fault_out on success. */
bool dut_fault_from_string(const char *text, DutFault *fault_out);

#endif
