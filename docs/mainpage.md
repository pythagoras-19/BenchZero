# BenchZero {#mainpage}

BenchZero is a compact automatic test station written in C17. It models the
interaction among an automatic tester, a simulated device under test (DUT), a
TCP transport, electrical-style measurements, and a final pass/fail report.

The minimum system consists of two single-threaded processes:

```text
benchzero_tester  -- newline-delimited TCP -->  dut_simulator
       |                                           |
       +-- validates limits and status             +-- owns DUT state
       +-- prints the final report                  +-- injects faults
```

## Quick start

Build, test, and run the passing scenario with:

```bash
./scripts/build_and_run.sh
```

Pass a fault name to demonstrate detection:

```bash
./scripts/build_and_run.sh overtemperature
```

Supported faults are `none`, `undervoltage`, `overvoltage`,
`overtemperature`, `self-test`, `stuck-status-bit`, and
`intermittent-timeout`.

## Documentation map

- @subpage architecture explains component boundaries, ownership, and data flow.
- @subpage protocol_spec defines every command, response, and framing rule.
- @subpage testing describes validation, exit codes, and fault expectations.
- The **Files** and **Data Structures** sections contain the C API reference.

## Building the documentation

Install Doxygen, configure the project, and build the `docs` target:

```bash
cmake -S . -B build -DBENCHZERO_ENABLE_DOCS=ON
cmake --build build --target docs
```

Open `build/docs/html/index.html` in a browser. Doxygen is a documentation-only
dependency; the simulator and tester have no third-party runtime dependencies.

