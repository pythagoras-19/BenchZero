#ifndef BENCHZERO_TEST_REPORT_H
#define BENCHZERO_TEST_REPORT_H

/** @file test_report.h
 *  @brief Test-result aggregation, limit checking, and report rendering.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/** Maximum number of results stored in one test session. */
#define BENCHZERO_MAX_RESULTS 32

/** Outcome of an individual check or complete session. */
typedef enum {
    TEST_RESULT_PASS,  /**< Test executed and met its requirement. */
    TEST_RESULT_FAIL,  /**< Test executed but did not meet its requirement. */
    TEST_RESULT_ERROR  /**< Test could not execute or yield valid data. */
} TestResult;

/** Controls the detail format used when printing a result. */
typedef enum {
    TEST_KIND_STEP,         /**< Named operation with no numeric detail. */
    TEST_KIND_MEASUREMENT,  /**< Floating-point value checked against a range. */
    TEST_KIND_STATUS        /**< Bit register checked against a disallowed mask. */
} TestKind;

/** One fully owned test result. Strings are copied into fixed-size fields. */
typedef struct {
    char name[64];             /**< Display name. */
    char unit[16];             /**< Measurement unit, when applicable. */
    TestResult result;         /**< Pass, fail, or execution error. */
    TestKind kind;             /**< Determines which detail fields are meaningful. */
    double actual;             /**< Measured floating-point value. */
    double minimum;            /**< Inclusive lower limit. */
    double maximum;            /**< Inclusive upper limit. */
    uint16_t actual_status;    /**< Observed status-register value. */
    uint16_t disallowed_mask;  /**< Bits that must all be clear. */
} MeasurementResult;

/** Fixed-capacity collection of results and cached outcome totals. */
typedef struct {
    MeasurementResult results[BENCHZERO_MAX_RESULTS]; /**< Owned result storage. */
    size_t result_count; /**< Number of occupied entries. */
    size_t passed_count; /**< Number of passing entries. */
    size_t failed_count; /**< Number of failing entries. */
    size_t error_count;  /**< Number of entries that could not execute. */
} TestSession;

/** Reset @p session to an empty collection. */
void test_session_initialize(TestSession *session);
/** Append a named nonnumeric step result. */
bool test_session_add_step(TestSession *session, const char *name, TestResult result);
/** Append a measurement and evaluate its inclusive range. */
bool test_session_add_measurement(TestSession *session, const char *name, double actual,
                                  double minimum, double maximum, const char *unit);
/** Append a status check which passes only when all disallowed bits are clear. */
bool test_session_add_status(TestSession *session, const char *name, uint16_t actual,
                             uint16_t disallowed_mask);
/** Return ERROR if any error exists, otherwise FAIL if any failure exists, else PASS. */
TestResult test_session_final_result(const TestSession *session);
/** Write the complete human-readable report to @p stream. */
void test_report_print(const TestSession *session, FILE *stream);

#endif
