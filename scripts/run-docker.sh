#!/usr/bin/env bash
# Offline runner with incremental build cache (build-docker/).
# Usage: ./scripts/run-docker.sh [--clean] [--explore] [--show ID] [extra check.py args...]
set -euo pipefail
cd "$(dirname "$0")/.."
image=${B1_IMAGE:-ykrsama/darkshine-simulation@sha256:b9d37fffd833f4d24cc6a5f48a0889554409e8ccd3d8b9859a81f95dab8b1842}
docker image inspect "$image" >/dev/null || {
  printf 'No cached image. Use the native build or set B1_IMAGE.\n' >&2
  exit 1
}

clean=0
explore=0
show_id=""
check_args=()
while (($#)); do
  case "$1" in
    --clean) clean=1; shift ;;
    --explore) explore=1; shift ;;
    --show)
      show_id="${2:?missing event id for --show}"
      check_args+=(--show "$show_id")
      shift 2
      ;;
    *) check_args+=("$1"); shift ;;
  esac
done

if ((clean)); then
  rm -rf "$PWD/build-docker"
fi
mkdir -p "$PWD/build-docker" "$PWD/out"
job=$(mktemp -d "$PWD/out/job.XXXXXXXX")
printf 'Output directory: %s\n' "$job"

docker run --rm --pull=never --network=none \
  -v "$PWD/B1:/lab/B1:ro" -v "$PWD/macros:/lab/macros:ro" \
  -v "$PWD/analysis:/lab/analysis:ro" \
  -v "$PWD/build-docker:/lab/build" -v "$job:/lab/out" \
  -w /lab "$image" bash -ec '
    explore=$1; show_id=$2; shift 2
    if [ ! -f build/CMakeCache.txt ]; then
      cmake -S B1 -B build -DWITH_GEANT4_UIVIS=OFF -DCMAKE_BUILD_TYPE=Release
    fi
    cmake --build build -j 4
    cd out
    ../build/exampleB1 ../macros/record.mac > record.log 2>&1
    python3 ../analysis/check.py b1_run0.root --events 1000 "$@"
    if [ "$explore" = 1 ]; then
      if [ -n "$show_id" ]; then
        python3 ../analysis/explore.py b1_run0.root --event "$show_id"
      else
        python3 ../analysis/explore.py b1_run0.root --event 14
      fi
    fi
  ' b1 "$explore" "$show_id" ${check_args[@]+"${check_args[@]}"}
printf 'ROOT file: %s/b1_run0.root\n' "$job"
