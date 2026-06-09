#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cmake -S "$root_dir" -B "$root_dir/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$root_dir/build"

mkdir -p "$root_dir/output"

"$root_dir/build/benchmark"

python3 "$root_dir/scripts/analyze.py" --input "$root_dir/output/results.csv" --output-dir "$root_dir/output"
