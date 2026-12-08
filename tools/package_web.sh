#!/usr/bin/env bash
set -euo pipefail
dir="${1:-build/web}"
out="$(pwd)/build/hamster-heist-web.zip"
for f in index.html index.js index.wasm index.data; do
  [[ -f "$dir/$f" ]] || { echo "missing $dir/$f - build the web target first" >&2; exit 1; }
done
rm -f "$out"
(cd "$dir" && zip -q "$out" index.html index.js index.wasm index.data)
echo "-> $out"
