#include "test_harness.h"

#include <stdio.h>

int main(void)
{
    (void)printf("BenchZero unit and component tests\n");
    run_dut_tests();
    run_protocol_tests();
    run_report_tests();
    run_socket_tests();

    (void)printf("\n%zu test cases, %zu assertions, %zu failures\n", test_stats.test_cases,
                 test_stats.assertions, test_stats.failures);
    return test_stats.failures == 0u ? 0 : 1;
}

