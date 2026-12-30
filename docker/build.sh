#!/usr/bin/env bash
#
# Run RoboPlay Make targets inside the Docker development container.
#
# Usage:
#   ./docker/build.sh             Build all
#   ./docker/build.sh clean       Clean build files
#

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd -- "${SCRIPT_DIR}/.." && pwd)"

if [[ $# -eq 0 ]]; then
    set -- all
fi

echo "Arguments: $*"
echo "Project directory: ${PROJECT_DIR}"

exec /usr/bin/docker run --rm \
    --user "$(id -u):$(id -g)" \
    -v "${PROJECT_DIR}:/workspace:Z" \
    -w /workspace \
    roboplay-build \
    make -j"$(nproc)" "$@"