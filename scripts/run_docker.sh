#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
fault="${1:-none}"

if [[ $# -gt 1 ]]; then
    echo "Usage: $0 [fault]" >&2
    exit 3
fi

if ! command -v docker >/dev/null 2>&1; then
    echo "Docker is required but was not found." >&2
    echo "Install Docker Desktop and run this script again." >&2
    exit 2
fi

if ! docker compose version >/dev/null 2>&1; then
    echo "Docker Compose is required but is not available." >&2
    exit 2
fi

cleanup() {
    docker compose --project-directory "${project_root}" down \
        --remove-orphans >/dev/null 2>&1 || true
}
trap cleanup EXIT INT TERM

export BENCHZERO_FAULT="${fault}"

echo "Building and running BenchZero in Docker with fault '${fault}'..."
set +e
docker compose \
    --project-directory "${project_root}" \
    up \
    --build \
    --abort-on-container-exit \
    --exit-code-from tester
tester_status=$?
set -e

echo
echo "Docker tester exit code: ${tester_status}"
exit "${tester_status}"

