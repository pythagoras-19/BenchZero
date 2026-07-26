# Architecture {#architecture}

## Components

`dut_simulator` is the server. It listens on a configured address, accepts one
tester at a time, creates a fresh ::DutState for that connection, processes
commands until `QUIT` or disconnect, then returns to `accept()`.

`benchzero_tester` is the client. It connects, performs a version handshake,
powers the device, enters active mode, collects three measurements, runs the
built-in self-test, and prints a ::TestSession.

`benchzero_core` contains four deliberately separate concerns:

| Module | Responsibility |
|---|---|
| `dut.c` | Device state transitions, readings, and deterministic faults |
| `protocol.c` | Text command parsing and response formatting |
| `socket_utils.c` | POSIX connection setup and reliable byte-stream I/O |
| `test_report.c` | Limits, masks, totals, final outcome, and display |

## UML component and domain diagram

```mermaid
classDiagram
    direction LR

    class DutSimulator {
        <<executable>>
        -DutState dut
        -int listening_socket
        -int client_socket
        +main(argc, argv) int
    }

    class BenchZeroTester {
        <<executable>>
        -TestSession session
        -int socket_fd
        +main(argc, argv) int
    }

    class DutState {
        +DutMode mode
        +DutFault fault
        +bool powered_on
        +float supply_voltage
        +float temperature_c
        +uint16_t status_register
        +uint32_t command_count
    }

    class DutAPI {
        <<module>>
        +dut_initialize(dut)
        +dut_set_fault(dut, fault)
        +dut_power_on(dut) DutResult
        +dut_power_off(dut) DutResult
        +dut_set_mode(dut, mode) DutResult
        +dut_read_voltage(dut, out) DutResult
        +dut_read_temperature(dut, out) DutResult
        +dut_read_status(dut, out) DutResult
        +dut_run_self_test(dut, out) DutResult
    }

    class Protocol {
        <<module>>
        +protocol_handle_command(dut, command, response, capacity, action) int
    }

    class SocketUtils {
        <<module>>
        +socket_listen(host, port, out) int
        +socket_accept_client(listener, out) int
        +socket_connect_to_host(host, port, out) int
        +socket_send_all(fd, buffer, length) int
        +socket_receive_line(fd, buffer, capacity) int
        +socket_close(fd)
    }

    class TestSession {
        +MeasurementResult results[32]
        +size_t result_count
        +size_t passed_count
        +size_t failed_count
        +size_t error_count
    }

    class MeasurementResult {
        +char name[64]
        +char unit[16]
        +TestResult result
        +TestKind kind
        +double actual
        +double minimum
        +double maximum
        +uint16_t actual_status
        +uint16_t disallowed_mask
    }

    class TestReport {
        <<module>>
        +test_session_initialize(session)
        +test_session_add_step(session, name, result) bool
        +test_session_add_measurement(session, name, actual, min, max, unit) bool
        +test_session_add_status(session, name, actual, mask) bool
        +test_session_final_result(session) TestResult
        +test_report_print(session, stream)
    }

    DutSimulator *-- DutState : owns per connection
    DutSimulator --> Protocol : dispatches commands
    DutSimulator --> SocketUtils : accepts and responds
    Protocol --> DutAPI : invokes
    DutAPI --> DutState : mutates and reads

    BenchZeroTester *-- TestSession : owns
    BenchZeroTester --> SocketUtils : connects and exchanges
    BenchZeroTester --> TestReport : records and prints
    TestSession *-- "0..32" MeasurementResult : contains

    BenchZeroTester ..> DutSimulator : TCP text protocol
```

The filled-diamond relationships identify direct ownership. Dashed dependency
from `BenchZeroTester` to `DutSimulator` represents the process boundary: the
tester never accesses ::DutState directly and communicates only through TCP.

## Happy-path control flow

The following diagram shows a nominal run with no injected fault. Protocol
details and error branches are intentionally collapsed so the complete
application lifecycle is visible at a glance.

```mermaid
flowchart TD
    A([Start BenchZero]) --> B[Build executables and run unit tests]
    B --> C[Start dut_simulator]
    C --> D[Bind TCP socket and listen]
    D --> E[Start benchzero_tester]
    E --> F[Connect tester to simulator]
    F --> G[HELLO protocol handshake]
    G --> H[POWER_ON]
    H --> I[DUT enters STANDBY]
    I --> J[SET_MODE ACTIVE]
    J --> K[DUT enters ACTIVE]

    K --> L[READ_VOLTAGE]
    L --> M[Record voltage against 4.750–5.250 V]
    M --> N[READ_TEMPERATURE]
    N --> O[Record temperature against -20–80 C]
    O --> P[READ_STATUS]
    P --> Q[Check status against disallowed mask 0x000F]
    Q --> R[RUN_SELF_TEST]
    R --> S[Record built-in self-test result]

    S --> T{All checks passed?}
    T -- Yes --> U[Print FINAL RESULT: PASS]
    U --> V[POWER_OFF]
    V --> W[QUIT]
    W --> X[Simulator sends BYE and closes client socket]
    X --> Y([Exit tester with code 0])
```

At each command step, the tester sends one newline-delimited request, the
simulator dispatches it through ::protocol_handle_command, the DUT API updates
or reads ::DutState, and the simulator returns exactly one response. The tester
adds each successful observation to ::TestSession before moving to the next
command.

## Request flow

```text
tester_main
  -> socket_send_all(command)
  -> TCP byte stream
  -> socket_receive_line()
  -> protocol_handle_command()
  -> dut_* operation
  -> formatted response
  -> socket_send_all(response)
  -> tester parses response
  -> test_session_add_*
  -> test_report_print()
```

TCP does not preserve application messages. ::socket_send_all handles partial
writes, and ::socket_receive_line reads until a newline rather than assuming one
`recv()` equals one command.

## Ownership and lifetime

- There is no dynamic allocation in the application.
- Each server connection owns one stack-allocated ::DutState.
- The tester owns one stack-allocated ::TestSession.
- ::TestSession copies names and units into fixed-size arrays.
- Socket descriptors belong to the executable that opened or accepted them and
  are closed through ::socket_close.
- Protocol buffers are caller-owned and have fixed capacities.

## State model

A device starts powered off in ::DUT_MODE_OFF. Successful power-on transitions
it to ::DUT_MODE_STANDBY. A powered device may transition between standby and
::DUT_MODE_ACTIVE. Power-off returns it to off and clears the command counter.
Normal reads require power, but the current implementation does not require
active mode.

Fault injection changes fixed readings and status bits, so repeated runs produce
the same results. `intermittent-timeout` is deterministic too: every third
counted DUT operation returns ::DUT_ERROR_TIMEOUT.

## Error boundaries

The domain layer returns ::DutResult. The protocol translates these results into
stable wire errors. The tester distinguishes a valid out-of-limit measurement
(`FAIL`) from inability to obtain a valid measurement (`ERROR`). This distinction
also controls the process exit code.
