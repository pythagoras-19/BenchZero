#include "test_harness.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

TestStats test_stats;

void test_case_begin(const char *name)
{
    test_stats.test_cases++;
    (void)printf("  TEST %s\n", name);
}

void test_check(bool condition, const char *expression, const char *file, int line)
{
    test_stats.assertions++;
    if (!condition) {
        test_stats.failures++;
        (void)fprintf(stderr, "%s:%d: assertion failed: %s\n", file, line, expression);
    }
}

void test_check_int(long long expected, long long actual, const char *expression,
                    const char *file, int line)
{
    test_stats.assertions++;
    if (expected != actual) {
        test_stats.failures++;
        (void)fprintf(stderr, "%s:%d: expected %s == %lld, got %lld\n", file, line, expression,
                      expected, actual);
    }
}

void test_check_string(const char *expected, const char *actual, const char *expression,
                       const char *file, int line)
{
    test_stats.assertions++;
    if (expected == NULL || actual == NULL || strcmp(expected, actual) != 0) {
        test_stats.failures++;
        (void)fprintf(stderr, "%s:%d: expected %s == \"%s\", got \"%s\"\n", file, line,
                      expression, expected != NULL ? expected : "(null)",
                      actual != NULL ? actual : "(null)");
    }
}

void test_check_near(double expected, double actual, double tolerance, const char *expression,
                     const char *file, int line)
{
    test_stats.assertions++;
    if (fabs(expected - actual) > tolerance) {
        test_stats.failures++;
        (void)fprintf(stderr, "%s:%d: expected %s near %.6f (+/- %.6f), got %.6f\n", file, line,
                      expression, expected, tolerance, actual);
    }
}

