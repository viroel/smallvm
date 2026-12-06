#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source_dir="$repo_root/chromeApp/webapp"
target_dir="$repo_root/android/app/src/main/assets/microblocks"

if [[ ! -f "$source_dir/microblocks.html" || ! -f "$source_dir/gp_wasm.js" ]]; then
  echo "Generated MicroBlocks browser assets are missing." >&2
  echo "Build chromeApp/emscripten first, then rerun this script." >&2
  exit 1
fi

mkdir -p "$target_dir"
find "$target_dir" -mindepth 1 ! -name README.md -exec rm -rf {} +
cp -a "$source_dir"/. "$target_dir"/
rm -f "$target_dir/README.md"
echo "Synchronized MicroBlocks assets into android/app/src/main/assets/microblocks"
