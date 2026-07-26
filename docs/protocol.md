# Text protocol {#protocol_spec}

BenchZero protocol version 1 is UTF-8-compatible ASCII text over TCP. Each
request and response ends with `\n`; incoming `\r\n` is also accepted. There is
exactly one response per complete command.

## Commands and successful responses

| Command | Response | Meaning |
|---|---|---|
| `HELLO` | `HELLO BENCHZERO_DUT 1` | Identify server and protocol version |
| `POWER_ON` | `OK` | Apply power and enter standby |
| `POWER_OFF` | `OK` | Remove power |
| `SET_MODE STANDBY` | `OK` | Enter standby mode |
| `SET_MODE ACTIVE` | `OK` | Enter active mode |
| `READ_VOLTAGE` | `VOLTAGE 5.020` | Supply voltage in volts |
| `READ_TEMPERATURE` | `TEMPERATURE 38.500` | Temperature in Celsius |
| `READ_STATUS` | `STATUS 0x0000` | Four-digit hexadecimal status register |
| `RUN_SELF_TEST` | `SELF_TEST PASS` | Built-in self-test outcome |
| `QUIT` | `BYE` | End the current session |

## Errors

Errors have the form `ERROR <REASON>`.

| Reason | Cause |
|---|---|
| `NOT_POWERED` | A powered-only operation was requested while off |
| `ALREADY_POWERED` | `POWER_ON` was repeated |
| `INVALID_MODE` | `SET_MODE` named an unsupported mode |
| `TIMEOUT` | Deterministic timeout fault triggered |
| `INVALID_COMMAND` | Command did not match the grammar |
| `COMMAND_TOO_LONG` | Input exceeded the fixed line buffer |
| `INTERNAL` | Defensive fallback for an unexpected domain error |

The maximum stored line size is ::BENCHZERO_MAX_LINE bytes including the C null
terminator. When a line is too long, the server drains through its newline,
returns `ERROR COMMAND_TOO_LONG`, and remains synchronized for the next command.

## Session example

```text
C: HELLO
S: HELLO BENCHZERO_DUT 1
C: POWER_ON
S: OK
C: SET_MODE ACTIVE
S: OK
C: READ_STATUS
S: STATUS 0x0000
C: QUIT
S: BYE
```

There is no authentication, encryption, concurrency, or compatibility
negotiation in version 1. Bind to localhost unless operating in a trusted test
network.

