#include "benchzero/test_report.h"
#include "test_harness.h"

#include <stdio.h>
#include <string.h>

static void inclusive_boundaries_pass(void)
{
    TestSession session;
    TEST_CASE("Measurement limits are inclusive");
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_measurement(&session, "minimum", 4.0, 4.0, 6.0, "V"));
    EXPECT_TRUE(test_session_add_measurement(&session, "maximum", 6.0, 4.0, 6.0, "V"));
    EXPECT_EQUAL(2, session.passed_count);
    EXPECT_EQUAL(TEST_RESULT_PASS, test_session_final_result(&session));
}

static void values_outside_limits_fail(void)
{
    TestSession session;
    TEST_CASE("Measurements below and above limits fail");
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_measurement(&session, "below", 3.999, 4.0, 6.0, "V"));
    EXPECT_TRUE(test_session_add_measurement(&session, "above", 6.001, 4.0, 6.0, "V"));
    EXPECT_EQUAL(2, session.failed_count);
    EXPECT_EQUAL(TEST_RESULT_FAIL, test_session_final_result(&session));
}

static void status_masks_check_only_disallowed_bits(void)
{
    TestSession session;
    TEST_CASE("Status checks use the disallowed mask");
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_status(&session, "allowed high bit", 0x8000u, 0x000fu));
    EXPECT_TRUE(test_session_add_status(&session, "disallowed low bit", 0x8001u, 0x000fu));
    EXPECT_EQUAL(TEST_RESULT_PASS, session.results[0].result);
    EXPECT_EQUAL(TEST_RESULT_FAIL, session.results[1].result);
}

static void errors_take_final_precedence(void)
{
    TestSession session;
    TEST_CASE("Execution errors take precedence over failures");
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_step(&session, "pass", TEST_RESULT_PASS));
    EXPECT_TRUE(test_session_add_step(&session, "fail", TEST_RESULT_FAIL));
    EXPECT_EQUAL(TEST_RESULT_FAIL, test_session_final_result(&session));
    EXPECT_TRUE(test_session_add_step(&session, "error", TEST_RESULT_ERROR));
    EXPECT_EQUAL(TEST_RESULT_ERROR, test_session_final_result(&session));
    EXPECT_EQUAL(TEST_RESULT_ERROR, test_session_final_result(NULL));
}

static void capacity_and_invalid_inputs_are_safe(void)
{
    TestSession session;
    size_t index;
    TEST_CASE("Session capacity and invalid inputs are rejected safely");
    test_session_initialize(&session);
    EXPECT_FALSE(test_session_add_step(NULL, "test", TEST_RESULT_PASS));
    EXPECT_FALSE(test_session_add_step(&session, NULL, TEST_RESULT_PASS));
    EXPECT_FALSE(test_session_add_measurement(&session, "bad limits", 1.0, 2.0, 1.0, "V"));
    EXPECT_FALSE(test_session_add_measurement(&session, "bad unit", 1.0, 0.0, 2.0, NULL));
    for (index = 0u; index < BENCHZERO_MAX_RESULTS; index++) {
        EXPECT_TRUE(test_session_add_step(&session, "entry", TEST_RESULT_PASS));
    }
    EXPECT_FALSE(test_session_add_step(&session, "overflow", TEST_RESULT_PASS));
    EXPECT_EQUAL(BENCHZERO_MAX_RESULTS, session.result_count);
}

static void owned_strings_are_bounded(void)
{
    TestSession session;
    char long_name[160];
    char long_unit[80];
    TEST_CASE("Result names and units are copied into bounded storage");
    memset(long_name, 'N', sizeof(long_name));
    memset(long_unit, 'U', sizeof(long_unit));
    long_name[sizeof(long_name) - 1u] = '\0';
    long_unit[sizeof(long_unit) - 1u] = '\0';
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_measurement(&session, long_name, 1.0, 0.0, 2.0, long_unit));
    EXPECT_EQUAL('\0', session.results[0].name[sizeof(session.results[0].name) - 1u]);
    EXPECT_EQUAL('\0', session.results[0].unit[sizeof(session.results[0].unit) - 1u]);
}

static void report_contains_required_details(void)
{
    TestSession session;
    FILE *stream;
    char output[2048];
    size_t count;
    TEST_CASE("Rendered report contains results, limits, masks, and final outcome");
    test_session_initialize(&session);
    EXPECT_TRUE(test_session_add_step(&session, "Connected", TEST_RESULT_PASS));
    EXPECT_TRUE(test_session_add_measurement(&session, "Voltage", 4.1, 4.75, 5.25, "V"));
    EXPECT_TRUE(test_session_add_status(&session, "Status", 0x0001u, 0x000fu));
    stream = tmpfile();
    EXPECT_TRUE(stream != NULL);
    if (stream == NULL) {
        return;
    }
    test_report_print(&session, stream);
    rewind(stream);
    count = fread(output, 1u, sizeof(output) - 1u, stream);
    output[count] = '\0';
    (void)fclose(stream);
    EXPECT_TRUE(strstr(output, "BENCHZERO AUTOMATIC TEST REPORT") != NULL);
    EXPECT_TRUE(strstr(output, "[FAIL] Voltage") != NULL);
    EXPECT_TRUE(strstr(output, "Required: 4.750 V to 5.250 V") != NULL);
    EXPECT_TRUE(strstr(output, "Disallowed mask: 0x000F") != NULL);
    EXPECT_TRUE(strstr(output, "FINAL RESULT: FAIL") != NULL);
    test_report_print(NULL, stdout);
    test_report_print(&session, NULL);
}

void run_report_tests(void)
{
    (void)printf("\nMeasurement validation and reports\n");
    inclusive_boundaries_pass();
    values_outside_limits_fail();
    status_masks_check_only_disallowed_bits();
    errors_take_final_precedence();
    capacity_and_invalid_inputs_are_safe();
    owned_strings_are_bounded();
    report_contains_required_details();
}

