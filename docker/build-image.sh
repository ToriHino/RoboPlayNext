#!/usr/bin/env bash
#
# Build the RoboPlay Docker development image.
#
# Usage:
#   ./docker/build-image.sh             Build using Docker cache
#   ./docker/build-image.sh --no-cache  Rebuild all layers
#

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

IMAGE_NAME="roboplay-build"
BUILD_OPTIONS=()

if [[ "${1:-}" == "--no-cache" ]]; then
    BUILD_OPTIONS+=(--no-cache)
elif [[ -n "${1:-}" ]]; then
    echo "Usage: $0 [--no-cache]"
    exit 1
fi

echo "Building ${IMAGE_NAME}..."

docker build \
    "${BUILD_OPTIONS[@]}" \
    --tag "${IMAGE_NAME}" \
    --file "${SCRIPT_DIR}/Dockerfile" \
    "${PROJECT_DIR}"

echo
echo "Docker image built successfully."

docker run --rm "${IMAGE_NAME}" sdcc --version
docker run --rm "${IMAGE_NAME}" hex2bin --version
