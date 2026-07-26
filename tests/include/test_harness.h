#ifndef BENCHZERO_TEST_HARNESS_H
#define BENCHZERO_TEST_HARNESS_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    size_t assertions;
    size_t failures;
    size_t test_cases;
} TestStats;

extern TestStats test_stats;

void test_case_begin(const char *name);
void test_check(bool condition, const char *expression, const char *file, int line);
void test_check_int(long long expected, long long actual, const char *expression,
                    const char *file, int line);
void test_check_string(const char *expected, const char *actual, const char *expression,
                       const char *file, int line);
void test_check_near(double expected, double actual, double tolerance, const char *expression,
                     const char *file, int line);

#define TEST_CASE(name) test_case_begin(name)
#define EXPECT_TRUE(value) test_check((value), #value, __FILE__, __LINE__)
#define EXPECT_FALSE(value) test_check(!(value), "!(" #value ")", __FILE__, __LINE__)
#define EXPECT_EQUAL(expected, actual)                                                             \
    test_check_int((long long)(expected), (long long)(actual), #actual, __FILE__, __LINE__)
#define EXPECT_STRING_EQUAL(expected, actual)                                                           \
    test_check_string((expected), (actual), #actual, __FILE__, __LINE__)
#define EXPECT_NEAR(expected, actual, tolerance)                                                 \
    test_check_near((expected), (actual), (tolerance), #actual, __FILE__, __LINE__)

void run_dut_tests(void);
void run_protocol_tests(void);
void run_report_tests(void);
void run_socket_tests(void);

#endif
