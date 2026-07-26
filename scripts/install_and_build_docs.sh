#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${project_root}/build-docs"
open_docs=true

if [[ "${1:-}" == "--no-open" ]]; then
    open_docs=false
elif [[ $# -gt 0 ]]; then
    echo "Usage: $0 [--no-open]" >&2
    exit 3
fi

if ! command -v brew >/dev/null 2>&1; then
    echo "Homebrew is required but was not found." >&2
    echo "Install it from https://brew.sh and run this script again." >&2
    exit 2
fi

if ! command -v doxygen >/dev/null 2>&1; then
    echo "Doxygen is not installed. Installing it with Homebrew..."
    brew install doxygen
else
    echo "Doxygen $(doxygen --version) is already installed."
fi

if command -v ninja >/dev/null 2>&1; then
    generator="Ninja"
else
    generator="Unix Makefiles"
fi

echo "Configuring the BenchZero documentation build..."
cmake \
    -S "${project_root}" \
    -B "${build_dir}" \
    -G "${generator}" \
    -DBENCHZERO_ENABLE_DOCS=ON \
    -DBENCHZERO_ENABLE_TESTS=OFF \
    -DBENCHZERO_ENABLE_SANITIZERS=OFF

echo "Generating Doxygen HTML..."
cmake --build "${build_dir}" --target docs

index_file="${build_dir}/docs/html/index.html"
if [[ ! -f "${index_file}" ]]; then
    echo "Doxygen finished, but the expected index was not created:" >&2
    echo "${index_file}" >&2
    exit 2
fi

echo
echo "Documentation generated successfully:"
echo "${index_file}"

if [[ "${open_docs}" == true ]]; then
    echo "Opening documentation..."
    open "${index_file}"
fi
