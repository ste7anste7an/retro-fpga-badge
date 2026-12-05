#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"

exec idf.py -C "$repo_dir/ESP" -B "$repo_dir/ESP/build" "$@" reconfigure
