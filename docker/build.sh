
#!/usr/bin/env bash
#
# Build RoboPlay inside Docker using a native Linux filesystem.
#
# Usage:
#   ./docker/build.sh
#   ./docker/build.sh clean
#

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd -- "${SCRIPT_DIR}/.." && pwd)"

if [[ $# -eq 0 ]]; then
    set -- all
fi

PLATFORM="$(uname -s)"
JOBS="$(nproc 2>/dev/null || echo 1)"

echo "Building RoboPlayNext..."
echo "Target: $*"
echo "Project: ${PROJECT_DIR}"

# Docker options
DOCKER_OPTIONS=(
    --rm
)

# Linux: run as the current host user and apply SELinux labels.
# Windows: use Docker's default container user.
if [[ "$PLATFORM" == "Linux" ]]; then
    DOCKER_OPTIONS+=(
        --user "$(id -u):$(id -g)"
    )

    SOURCE_MOUNT_OPTIONS=":ro,z"
    OUTPUT_MOUNT_OPTIONS=":z"
else
    SOURCE_MOUNT_OPTIONS=":ro"
    OUTPUT_MOUNT_OPTIONS=""
fi

# Handle clean
if [[ "$1" == "clean" ]]; then
    exec docker run "${DOCKER_OPTIONS[@]}" \
        -v "${PROJECT_DIR}:/workspace${OUTPUT_MOUNT_OPTIONS}" \
        -w /workspace \
        roboplay-build \
        make clean
fi

# Build inside container
mkdir -p "${PROJECT_DIR}/build"
exec docker run "${DOCKER_OPTIONS[@]}" \
    -v "${PROJECT_DIR}:/source${SOURCE_MOUNT_OPTIONS}" \
    -v "${PROJECT_DIR}/build:/output-build${OUTPUT_MOUNT_OPTIONS}" \
    -v "${PROJECT_DIR}/msx:/output-msx${OUTPUT_MOUNT_OPTIONS}" \
    roboplay-build \
    sh -c '
      set -e

      mkdir -p /tmp/roboplay
      cp -a /source/. /tmp/roboplay/

      cd /tmp/roboplay

      JOBS="$1"
      shift

      make -j"$JOBS" "$@"

      # Copy generated build artifacts back to the host filesystem
      if [ -d build ]; then
          cp -a build/. /output-build/
      fi

      # Copy generated MSX files back to the host filesystem
      if [ -d msx ]; then
          cp -a msx/. /output-msx/
      fi

      # Ensure generated player files are available in the MSX directory
      if [ -d build/players ]; then
          mkdir -p /output-msx/PLAYERS
          cp -a build/players/*.PLY /output-msx/PLAYERS/
      fi
    ' sh "${JOBS}" "$@"
