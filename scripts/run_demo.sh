#!/usr/bin/env bash
set -euo pipefail

port="${BENCHZERO_PORT:-19000}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
server_log="$(mktemp)"

"${root}/build/dut_simulator" --port "${port}" --fault none >"${server_log}" 2>&1 &
dut_pid=$!
cleanup() {
    kill "${dut_pid}" 2>/dev/null || true
    wait "${dut_pid}" 2>/dev/null || true
    rm -f "${server_log}"
}
trap cleanup EXIT

for _ in {1..50}; do
    if grep -q "Listening on" "${server_log}"; then
        break
    fi
    sleep 0.02
done

"${root}/build/benchzero_tester" --port "${port}"

