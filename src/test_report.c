/** @file test_report.c
 *  @brief Measurement evaluation, session aggregation, and report output.
 */
#include "benchzero/test_report.h"

#include <string.h>

/**
 * @brief Convert a test outcome to its report label.
 * @param result Outcome to translate.
 * @return Pointer to a static `PASS`, `FAIL`, or `ERROR` string.
 */
static const char *result_name(TestResult result)
{
    switch (result) {
    case TEST_RESULT_PASS:
        return "PASS";
    case TEST_RESULT_FAIL:
        return "FAIL";
    case TEST_RESULT_ERROR:
        return "ERROR";
    }
    return "ERROR";
}

/**
 * @brief Allocate the next fixed-capacity result slot and update session totals.
 * @param session Session that owns the result storage.
 * @param name Display name copied into the result.
 * @param result Initial outcome used to update cached counts.
 * @return Pointer to the new slot, or NULL for invalid input or a full session.
 */
static MeasurementResult *reserve_result(TestSession *session, const char *name,
                                         TestResult result)
{
    MeasurementResult *entry;
    if (session == NULL || name == NULL || session->result_count >= BENCHZERO_MAX_RESULTS) {
        return NULL;
    }
    entry = &session->results[session->result_count++];
    memset(entry, 0, sizeof(*entry));
    (void)snprintf(entry->name, sizeof(entry->name), "%s", name);
    entry->result = result;
    if (result == TEST_RESULT_PASS) {
        session->passed_count++;
    } else if (result == TEST_RESULT_FAIL) {
        session->failed_count++;
    } else {
        session->error_count++;
    }
    return entry;
}

void test_session_initialize(TestSession *session)
{
    if (session != NULL) {
        memset(session, 0, sizeof(*session));
    }
}

bool test_session_add_step(TestSession *session, const char *name, TestResult result)
{
    MeasurementResult *entry = reserve_result(session, name, result);
    if (entry == NULL) {
        return false;
    }
    entry->kind = TEST_KIND_STEP;
    return true;
}

bool test_session_add_measurement(TestSession *session, const char *name, double actual,
                                  double minimum, double maximum, const char *unit)
{
    TestResult result;
    MeasurementResult *entry;
    if (minimum > maximum || unit == NULL) {
        return false;
    }
    result = actual >= minimum && actual <= maximum ? TEST_RESULT_PASS : TEST_RESULT_FAIL;
    entry = reserve_result(session, name, result);
    if (entry == NULL) {
        return false;
    }
    entry->kind = TEST_KIND_MEASUREMENT;
    entry->actual = actual;
    entry->minimum = minimum;
    entry->maximum = maximum;
    (void)snprintf(entry->unit, sizeof(entry->unit), "%s", unit);
    return true;
}

bool test_session_add_status(TestSession *session, const char *name, uint16_t actual,
                             uint16_t disallowed_mask)
{
    MeasurementResult *entry = reserve_result(
        session, name, (actual & disallowed_mask) == 0u ? TEST_RESULT_PASS : TEST_RESULT_FAIL);
    if (entry == NULL) {
        return false;
    }
    entry->kind = TEST_KIND_STATUS;
    entry->actual_status = actual;
    entry->disallowed_mask = disallowed_mask;
    return true;
}

TestResult test_session_final_result(const TestSession *session)
{
    if (session == NULL || session->error_count > 0u) {
        return TEST_RESULT_ERROR;
    }
    return session->failed_count > 0u ? TEST_RESULT_FAIL : TEST_RESULT_PASS;
}

void test_report_print(const TestSession *session, FILE *stream)
{
    size_t index;
    if (session == NULL || stream == NULL) {
        return;
    }
    (void)fprintf(stream, "BENCHZERO AUTOMATIC TEST REPORT\n");
    (void)fprintf(stream, "==================================================\n\n");
    for (index = 0u; index < session->result_count; index++) {
        const MeasurementResult *entry = &session->results[index];
        (void)fprintf(stream, "[%s] %s\n", result_name(entry->result), entry->name);
        if (entry->kind == TEST_KIND_MEASUREMENT) {
            (void)fprintf(stream, "       Actual: %.3f %s\n", entry->actual, entry->unit);
            (void)fprintf(stream, "       Required: %.3f %s to %.3f %s\n", entry->minimum,
                          entry->unit, entry->maximum, entry->unit);
        } else if (entry->kind == TEST_KIND_STATUS) {
            (void)fprintf(stream, "       Actual: 0x%04X\n",
                          (unsigned int)entry->actual_status);
            (void)fprintf(stream, "       Disallowed mask: 0x%04X\n",
                          (unsigned int)entry->disallowed_mask);
        }
    }
    (void)fprintf(stream, "\nFINAL RESULT: %s\n", result_name(test_session_final_result(session)));
}
