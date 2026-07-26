#!/usr/bin/env bash
set -euo pipefail

fault="${1:-overtemperature}"
port="${BENCHZERO_PORT:-19001}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
server_log="$(mktemp)"

"${root}/build/dut_simulator" --port "${port}" --fault "${fault}" >"${server_log}" 2>&1 &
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

set +e
"${root}/build/benchzero_tester" --port "${port}"
status=$?
set -e
if [[ ${status} -ne 1 ]]; then
    echo "Expected tester exit code 1, got ${status}" >&2
    exit 1
fi

