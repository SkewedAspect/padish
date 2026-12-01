#!/usr/bin/env bash
#-----------------------------------------------------------------------------------------------------------------------
# Windows cross compilers for the padish image
#
# mingw-lite's GCC builds target XP and Windows 7 with msvcrt and runtime libraries that only call APIs those versions
# have. llvm-mingw targets Windows 10 and later, x64 and ARM64.
#-----------------------------------------------------------------------------------------------------------------------

set -euo pipefail

MINGW_LITE=https://github.com/redpanda-cpp/mingw-lite/releases/download/16.2.0-r1
LLVM_MINGW_RELEASE=https://github.com/mstorsjo/llvm-mingw/releases/download/20261117
LLVM_MINGW=$LLVM_MINGW_RELEASE/llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64.tar.xz
LLVM_MINGW_SHA256=e7a15a49a2ea95e9f3d8a9d0cfabe5052a4b10fb4777cc54de5a8c27b64bb701

# download <url> <sha256> <file>
download()
{
    curl -fsSL -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --quiet
}

# install_mingw_lite <archive> <sha256> <dir>
install_mingw_lite()
{
    local work
    work=$(mktemp -d)
    download "$MINGW_LITE/$1" "$2" "$work/mingw.tar.zst"
    tar --zstd -xf "$work/mingw.tar.zst" -C "$work"

    # The archive is split into packages meant to be overlay-mounted on /usr/local; one merged copy works the same.
    mkdir -p "$3"
    for package in binutils crt-target gcc gcc-lib headers mcfgthread winpthreads
    do
        cp -a "$work"/*/AAB/$package/usr/local/. "$3/"
    done
    rm -rf "$work"
}

install_mingw_lite x-mingw32-msvcrt_win2000-16.2.0-r1.tar.zst \
    10e67c011f0417e355c2d62ac1d888a639b41c54385e4e4cc5f2324ccb66209f /opt/mingw-xp
install_mingw_lite x-mingw64-msvcrt-16.2.0-r1.tar.zst \
    16c9c4f5e2e65012db4e6a72a25332ceef90145262af466d1d54325aec086da4 /opt/mingw-win7

download "$LLVM_MINGW" "$LLVM_MINGW_SHA256" /tmp/llvm-mingw.tar.xz
mkdir -p /opt/llvm-mingw
tar -xJf /tmp/llvm-mingw.tar.xz -C /opt/llvm-mingw --strip-components 1
rm /tmp/llvm-mingw.tar.xz

#-----------------------------------------------------------------------------------------------------------------------
