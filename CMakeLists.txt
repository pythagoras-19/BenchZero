cmake_minimum_required(VERSION 3.20)
project(BenchZero VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(BENCHZERO_ENABLE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
option(BENCHZERO_ENABLE_TESTS "Build tests" ON)
option(BENCHZERO_ENABLE_DOCS "Add the Doxygen documentation target when available" ON)

add_library(benchzero_core
    src/dut.c
    src/protocol.c
    src/socket_utils.c
    src/test_report.c
)
target_include_directories(benchzero_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(MSVC)
    target_compile_options(benchzero_core PRIVATE /W4)
else()
    target_compile_options(benchzero_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    if(BENCHZERO_ENABLE_SANITIZERS)
        target_compile_options(benchzero_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(benchzero_core PUBLIC -fsanitize=address,undefined)
    endif()
endif()

if(BENCHZERO_ENABLE_DOCS)
    find_package(Doxygen QUIET)
    if(Doxygen_FOUND)
        set(DOXYGEN_IN "${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in")
        set(DOXYGEN_OUT "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile")
        configure_file("${DOXYGEN_IN}" "${DOXYGEN_OUT}" @ONLY)
        add_custom_target(
            docs
            COMMAND "${DOXYGEN_EXECUTABLE}" "${DOXYGEN_OUT}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Generating BenchZero API documentation"
            VERBATIM
        )
    else()
        message(STATUS "Doxygen not found; the 'docs' target will not be available")
    endif()
endif()

add_executable(dut_simulator src/dut_main.c)
target_link_libraries(dut_simulator PRIVATE benchzero_core)

add_executable(benchzero_tester src/tester_main.c)
target_link_libraries(benchzero_tester PRIVATE benchzero_core)

if(BENCHZERO_ENABLE_TESTS)
    enable_testing()
    add_executable(benchzero_tests
        tests/test_main.c
        tests/test_harness.c
        tests/test_dut.c
        tests/test_protocol.c
        tests/test_report.c
        tests/test_socket_utils.c
    )
    target_include_directories(
        benchzero_tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/include"
    )
    target_link_libraries(benchzero_tests PRIVATE benchzero_core)
    if(UNIX AND NOT APPLE)
        target_link_libraries(benchzero_tests PRIVATE m)
    endif()

    add_test(NAME unit_and_component_tests COMMAND benchzero_tests)
    set_tests_properties(unit_and_component_tests PROPERTIES LABELS "unit;component")

    find_program(BASH_EXECUTABLE bash)
    if(BASH_EXECUTABLE)
        function(add_benchzero_e2e_test fault expected_exit expected_result expected_fragment)
            string(REPLACE "-" "_" test_suffix "${fault}")
            add_test(
                NAME "e2e_${test_suffix}"
                COMMAND
                    "${BASH_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_test.sh"
                    "$<TARGET_FILE:dut_simulator>"
                    "$<TARGET_FILE:benchzero_tester>"
                    "${fault}"
                    "${expected_exit}"
                    "${expected_result}"
                    "${expected_fragment}"
            )
            set_tests_properties(
                "e2e_${test_suffix}"
                PROPERTIES
                    LABELS "integration"
                    RUN_SERIAL TRUE
                    TIMEOUT 10
            )
        endfunction()

        add_benchzero_e2e_test(none 0 PASS "[PASS] Built-in self-test")
        add_benchzero_e2e_test(undervoltage 1 FAIL "[FAIL] Supply voltage")
        add_benchzero_e2e_test(overvoltage 1 FAIL "[FAIL] Supply voltage")
        add_benchzero_e2e_test(overtemperature 1 FAIL "[FAIL] Temperature")
        add_benchzero_e2e_test(self-test 1 FAIL "[FAIL] Built-in self-test")
        add_benchzero_e2e_test(stuck-status-bit 1 FAIL "[FAIL] Status register")
        add_benchzero_e2e_test(intermittent-timeout 2 ERROR "[ERROR] Supply voltage")
    else()
        message(STATUS "Bash not found; end-to-end tests will not be available")
    endif()
endif()
