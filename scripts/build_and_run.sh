#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${project_root}/build-app"
host="${BENCHZERO_HOST:-127.0.0.1}"
port="${BENCHZERO_PORT:-9000}"
fault="${1:-none}"
server_log="$(mktemp "${TMPDIR:-/tmp}/benchzero-server.XXXXXX")"
dut_pid=""

cleanup() {
    if [[ -n "${dut_pid}" ]]; then
        kill "${dut_pid}" 2>/dev/null || true
        wait "${dut_pid}" 2>/dev/null || true
    fi
    rm -f "${server_log}"
}
trap cleanup EXIT INT TERM

if command -v ninja >/dev/null 2>&1; then
    generator="Ninja"
else
    generator="Unix Makefiles"
fi

echo "Configuring BenchZero (${generator})..."
cmake \
    -S "${project_root}" \
    -B "${build_dir}" \
    -G "${generator}" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DBENCHZERO_ENABLE_SANITIZERS=ON \
    -DBENCHZERO_ENABLE_TESTS=ON

echo "Compiling BenchZero..."
cmake --build "${build_dir}" --parallel

echo "Running unit tests..."
ctest --test-dir "${build_dir}" --output-on-failure

echo "Starting DUT simulator with fault '${fault}'..."
"${build_dir}/dut_simulator" \
    --host "${host}" \
    --port "${port}" \
    --fault "${fault}" \
    >"${server_log}" 2>&1 &
dut_pid=$!

ready=false
for _ in {1..100}; do
    if grep -q "Listening on" "${server_log}"; then
        ready=true
        break
    fi
    if ! kill -0 "${dut_pid}" 2>/dev/null; then
        echo "DUT simulator stopped before becoming ready:" >&2
        cat "${server_log}" >&2
        exit 2
    fi
    sleep 0.02
done

if [[ "${ready}" != true ]]; then
    echo "Timed out waiting for the DUT simulator:" >&2
    cat "${server_log}" >&2
    exit 2
fi

echo "Running tester against ${host}:${port}..."
set +e
"${build_dir}/benchzero_tester" --host "${host}" --port "${port}"
tester_status=$?
set -e

echo
echo "Tester exit code: ${tester_status}"
exit "${tester_status}"
