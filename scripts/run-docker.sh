#!/usr/bin/env bash
# Optional, offline runner. Requires a cached image with Geant4, CMake and PyROOT.
set -euo pipefail
cd "$(dirname "$0")/.."
image=${B1_IMAGE:-ykrsama/darkshine-simulation@sha256:b9d37fffd833f4d24cc6a5f48a0889554409e8ccd3d8b9859a81f95dab8b1842}
docker image inspect "$image" >/dev/null || {
  printf 'No cached image. Use the native build or set B1_IMAGE.\n' >&2
  exit 1
}
mkdir -p out
job=$(mktemp -d "$PWD/out/job.XXXXXXXX")
printf 'Output directory: %s\n' "$job"
docker run --rm --pull=never --network=none \
  -v "$PWD/B1:/lab/B1:ro" -v "$PWD/macros:/lab/macros:ro" \
  -v "$PWD/analysis:/lab/analysis:ro" -v "$job:/lab/out" \
  -w /lab "$image" bash -ec '
    cmake -S B1 -B build -DWITH_GEANT4_UIVIS=OFF -DCMAKE_BUILD_TYPE=Release
    cmake --build build -j 4
    cd out
    ../build/exampleB1 ../macros/record.mac > record.log 2>&1
    python3 ../analysis/check.py b1_run0.root --events 1000 "$@"
  ' b1 "$@"
printf 'ROOT file: %s/b1_run0.root\n' "$job"
