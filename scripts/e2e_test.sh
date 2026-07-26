#!/usr/bin/env bash

set -euo pipefail

if [[ $# -ne 6 ]]; then
    echo "Usage: $0 <simulator> <tester> <fault> <exit> <result> <fragment>" >&2
    exit 3
fi

simulator=$1
tester=$2
fault=$3
expected_exit=$4
expected_result=$5
expected_fragment=$6
port=$((20000 + ($$ % 20000)))
server_log="$(mktemp "${TMPDIR:-/tmp}/benchzero-e2e-server.XXXXXX")"
tester_log="$(mktemp "${TMPDIR:-/tmp}/benchzero-e2e-tester.XXXXXX")"
server_pid=""

cleanup() {
    if [[ -n "${server_pid}" ]]; then
        kill "${server_pid}" 2>/dev/null || true
        wait "${server_pid}" 2>/dev/null || true
    fi
    rm -f "${server_log}" "${tester_log}"
}
trap cleanup EXIT INT TERM

"${simulator}" --host 127.0.0.1 --port "${port}" --fault "${fault}" >"${server_log}" 2>&1 &
server_pid=$!

ready=false
for _ in {1..100}; do
    if grep -Fq "Listening on 127.0.0.1:${port}" "${server_log}"; then
        ready=true
        break
    fi
    if ! kill -0 "${server_pid}" 2>/dev/null; then
        echo "Simulator exited before becoming ready:" >&2
        sed -n '1,120p' "${server_log}" >&2
        exit 1
    fi
    sleep 0.02
done

if [[ "${ready}" != true ]]; then
    echo "Timed out waiting for simulator on port ${port}" >&2
    sed -n '1,120p' "${server_log}" >&2
    exit 1
fi

set +e
"${tester}" --host 127.0.0.1 --port "${port}" >"${tester_log}" 2>&1
actual_exit=$?
set -e

if [[ "${actual_exit}" -ne "${expected_exit}" ]]; then
    echo "Fault '${fault}': expected exit ${expected_exit}, got ${actual_exit}" >&2
    sed -n '1,200p' "${tester_log}" >&2
    exit 1
fi

if ! grep -Fq "FINAL RESULT: ${expected_result}" "${tester_log}"; then
    echo "Fault '${fault}': missing final result ${expected_result}" >&2
    sed -n '1,200p' "${tester_log}" >&2
    exit 1
fi

if ! grep -Fq "${expected_fragment}" "${tester_log}"; then
    echo "Fault '${fault}': missing expected report line: ${expected_fragment}" >&2
    sed -n '1,200p' "${tester_log}" >&2
    exit 1
fi

echo "Verified fault '${fault}': exit=${actual_exit}, result=${expected_result}"
