#!/usr/bin/env bash
# Builds and tests nothing but the build: the whole tree with the CI's compiler
# (ubuntu:24.04's GCC 13.3, the runner's image), warnings as errors through the
# `test` preset, before a snapshot or release is public (0.3:E21.T95).
#
# Usage: packaging/ci-compiler-build.sh EXPORT_DIR
#   EXPORT_DIR  the exported tree (read-only in the container; nothing is written back)
# Exit: 0 clean build, 1 a compiler error or warning (its messages are printed), 2 usage.
# The container needs the network: apt installs the tools, CPM fetches the dependencies.
set -euo pipefail

IMAGE="ubuntu@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09"

if [ "$#" -ne 1 ]; then
    echo "usage: $0 EXPORT_DIR" >&2
    exit 2
fi
if [ ! -d "$1" ]; then
    echo "$0: no folder $1" >&2
    exit 2
fi
export_dir=$(cd "$1" && pwd)

if docker run --rm --cpus 2 --memory 4g \
    --mount "type=bind,source=$export_dir,target=/export,readonly" \
    "$IMAGE" bash -euo pipefail -c '
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends cmake g++ ninja-build git python3 ca-certificates
        work=$(mktemp -d)
        cp -a /export "$work/src"
        cd "$work/src"
        cmake --preset test
        cmake --build --preset test -j 2
    '; then
    echo "ci-compiler build: clean ($IMAGE)"
    exit 0
else
    status=$?
    echo "ci-compiler build: FAILED with exit $status ($IMAGE)" >&2
    exit 1
fi
