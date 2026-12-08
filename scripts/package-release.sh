#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
    printf 'Usage: %s <version> [build-directory]\n' "$0" >&2
    exit 2
fi
version="$1"
build_directory="${2:-switch}"
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]]; then
    printf 'Invalid release version: %s\n' "$version" >&2
    exit 2
fi
repo="$(cd "$(dirname "$0")/.." && pwd)"
nro="$repo/build/$build_directory/NxNow.nro"
if [[ ! -f "$nro" ]]; then
    printf 'Missing build artifact: %s\n' "$nro" >&2
    exit 1
fi
# The Switch 2 build (build/switch2) is published as NxNow-Switch2.nro.
verify_options=()
asset_name=NxNow.nro
if [[ "$build_directory" == switch2 ]]; then
    verify_options=(--switch2)
    asset_name=NxNow-Switch2.nro
fi
python3 "$repo/scripts/verify-nro-assets.py" "$nro" --resources "$repo/resources" ${verify_options[@]+"${verify_options[@]}"}
release_directory="$repo/../NxNow$version"
mkdir -p "$release_directory"
cp "$nro" "$release_directory/$asset_name"
printf 'Packaged standalone NRO: %s/%s\n' "$release_directory" "$asset_name"
