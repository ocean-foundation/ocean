#!/usr/bin/env bash
set -euo pipefail

# Pin the bundle and the Homebrew tools together: both use LLVM 22.1.8.
tag=v0.4.0
target=x86_64-macos
archive="ocean-deps_${tag}_${target}.tar.xz"
manifest="SHA256SUMS_${target}.txt"
directory=$(mktemp -d "${RUNNER_TEMP}/ocean-llvm.XXXXXX")
toolchain="$directory/toolchain"
mkdir "$toolchain"
cd "$directory"

gh release download "$tag" --repo ocean-foundation/ocean --pattern "$archive" --pattern "$manifest"
digest=$(awk -v file="$archive" '$2 == file { print $1 }' "$manifest")
printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 -c -
# CI uses the runner's SDK and its system libffi.
tar -xf "$archive" -C "$toolchain" --exclude bin/clang.cfg

# Official Intel bottle compatible with Sonoma and later. Extract only the
# tools missing from the Ocean bundle, which already has their dylibs.
# https://github.com/Homebrew/homebrew-core/blob/0eda20cca0d37ed1979c65fb7bd27a34336108da/Formula/l/llvm%4022.rb
bottle_repo=homebrew/core/llvm/22
bottle_digest=7532f55fe6277c80b610036b41c53e547c76416e118bad15e5731b877786ba96
token=$(curl -fsSL --retry 3 "https://ghcr.io/token?service=ghcr.io&scope=repository:${bottle_repo}:pull" |
    python3 -c 'import json, sys; print(json.load(sys.stdin)["token"])')
curl -fsSL --retry 3 -H "Authorization: Bearer $token" \
    "https://ghcr.io/v2/$bottle_repo/blobs/sha256:$bottle_digest" -o llvm-bottle.tar.gz
printf '%s  %s\n' "$bottle_digest" llvm-bottle.tar.gz | shasum -a 256 -c -
bottle_bin=llvm@22/22.1.8/bin
tar -xf llvm-bottle.tar.gz "$bottle_bin/llvm-link" "$bottle_bin/llvm-nm" "$bottle_bin/opt"
cp "$bottle_bin/"{llvm-link,llvm-nm,opt} "$toolchain/bin/"

# These LLD and LLVM archive tools select their mode by executable name.
ln -s ld.lld "$toolchain/bin/wasm-ld"
ln -s llvm-ar "$toolchain/bin/llvm-dlltool"
for tool in clang ld64.lld wasm-ld llvm-ar llvm-ranlib llvm-link llvm-nm opt; do
    "$toolchain/bin/$tool" --version
done
printf 'EXPORTS\n    probe\n' > probe.def
"$toolchain/bin/llvm-dlltool" -m i386:x86-64 -D probe.dll -d probe.def -l probe.lib
printf '%s\n' "$toolchain/bin" >> "$GITHUB_PATH"
sdk=$(xcrun --sdk macosx --show-sdk-path)
printf 'SDKROOT=%s\n' "$sdk" >> "$GITHUB_ENV"
