#!/usr/bin/env bash
# Builds the Linux archive in the manylinux_2_28 image (glibc 2.28, GCC 14), so
# the programs run on every Linux with glibc 2.28 or later (0.3:E21.T80).
#
# Usage: packaging/build-linux.sh EXPORT_DIR OUT_DIR
#   EXPORT_DIR  the release export (read-only in the container)
#   OUT_DIR     receives ptasm-<version>-linux-x86_64.tar.gz
# The container needs the network: CPM fetches the dependencies at configure.
set -euo pipefail

IMAGE="quay.io/pypa/manylinux_2_28_x86_64@sha256:70ef1f19865cfe172f19bc340a8937d119f29a00822803ae3f1880a6e5ae4de7"

if [ "$#" -ne 2 ]; then
    echo "usage: $0 EXPORT_DIR OUT_DIR" >&2
    exit 2
fi
export_dir=$(cd "$1" && pwd)
mkdir -p "$2"
out_dir=$(cd "$2" && pwd)

version=$(sed -n 's/^set(PTASM_VERSION \([0-9][0-9.]*\)).*/\1/p' "$export_dir/CMakeLists.txt")
if [ -z "$version" ]; then
    echo "$0: no PTASM_VERSION in $export_dir/CMakeLists.txt" >&2
    exit 1
fi

docker run --rm --cpus 2 --memory 4g \
    --user "$(id -u):$(id -g)" \
    --mount "type=bind,source=$export_dir,target=/export,readonly" \
    --mount "type=bind,source=$out_dir,target=/out" \
    --env "PTASM_VERSION=$version" \
    "$IMAGE" bash -euo pipefail -c '
        name="ptasm-${PTASM_VERSION}-linux-x86_64"
        work=$(mktemp -d)
        cp -a /export "$work/src"
        cmake -S "$work/src" -B "$work/build" -G "Unix Makefiles" \
            -DCMAKE_BUILD_TYPE=Release \
            -DPTASM_SOURCE_TREE_LOOKUP=OFF \
            -DBUILD_TESTING=OFF \
            -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
        cmake --build "$work/build" -j 2 --target ptasm ptbsp ptsim
        stage="$work/stage/$name"
        mkdir -p "$stage"
        cmake --install "$work/build" --component ptasm --strip --prefix "$stage"
        cp "$work/src/LICENSE" "$work/src/THIRD_PARTY_NOTICES.md" "$stage/"
        cp "$stage/share/doc/ptasm/README-linux.md" "$stage/README.md"
        tar -C "$work/stage" --sort=name --owner=0 --group=0 --numeric-owner \
            -czf "/out/$name.tar.gz" "$name"
    '
echo "wrote $out_dir/ptasm-$version-linux-x86_64.tar.gz"
