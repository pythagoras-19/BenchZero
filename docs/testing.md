# Testing and operation {#testing}

## Automated checks

The `benchzero_tests` executable uses a small dependency-free harness and
separate suites for DUT state, protocol behavior, report evaluation, and socket
framing. Coverage includes initialization, null pointers, every state
transition, every deterministic fault, inclusive limits, fixed-capacity
handling, rendered report contents, CRLF input, oversized-line recovery, and
disconnect behavior.

Run it through CTest:

```bash
ctest --test-dir build --output-on-failure
```

CTest labels allow the in-process and process-level layers to run separately:

```bash
ctest --test-dir build -L unit --output-on-failure
ctest --test-dir build -L integration --output-on-failure
```

Seven end-to-end tests launch the real simulator and tester executables over
localhost TCP. Together they verify the passing DUT and every supported fault,
including tester exit code, final result, and a fault-specific report line.

The all-in-one script configures, compiles, runs CTest, launches the simulator,
and executes the tester:

```bash
./scripts/build_and_run.sh [fault]
```

Environment variables `BENCHZERO_HOST` and `BENCHZERO_PORT` override its default
endpoint (`127.0.0.1:9000`).

## Expected fault outcomes

| Fault | Expected tester outcome |
|---|---|
| `none` | PASS |
| `undervoltage` | FAIL: voltage and status |
| `overvoltage` | FAIL: voltage and status |
| `overtemperature` | FAIL: temperature and status |
| `self-test` | FAIL: status and built-in self-test |
| `stuck-status-bit` | FAIL: status |
| `intermittent-timeout` | ERROR: one or more operations unavailable |

## Exit codes

| Code | Meaning |
|---:|---|
| 0 | All required tests passed |
| 1 | At least one executed test failed |
| 2 | Test execution or communication error |
| 3 | Invalid command-line configuration |

An `ERROR` takes precedence over a `FAIL` in ::test_session_final_result because
an incomplete test sequence cannot establish the full quality of the DUT.

## Sanitizers

Enable AddressSanitizer and UndefinedBehaviorSanitizer in a debug build:

```bash
cmake -S . -B build-debug \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBENCHZERO_ENABLE_SANITIZERS=ON
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
```
