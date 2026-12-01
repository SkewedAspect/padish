#!/usr/bin/env bash
#-----------------------------------------------------------------------------------------------------------------------
# Ubuntu build tools for padish
#-----------------------------------------------------------------------------------------------------------------------

set -euo pipefail

sudo DEBIAN_FRONTEND=noninteractive apt-get update -qq
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq build-essential cmake ninja-build ccache pkg-config \
    libgtk-3-dev >/dev/null

cmake --version | head -1
g++ --version | head -1

#-----------------------------------------------------------------------------------------------------------------------
# Windows XP cross compiler
#
# mingw-lite's XP build of GCC: msvcrt, winpthreads, and runtime libraries that only call XP-era APIs. Its tools are
# x86_64 Linux binaries, so on arm64 they run under qemu-user.
#-----------------------------------------------------------------------------------------------------------------------

MINGW_XP_RELEASE=https://github.com/redpanda-cpp/mingw-lite/releases/download/16.2.0-r1
MINGW_XP_URL=$MINGW_XP_RELEASE/x-mingw32-msvcrt_win2000-16.2.0-r1.tar.zst
MINGW_XP_SHA256=10e67c011f0417e355c2d62ac1d888a639b41c54385e4e4cc5f2324ccb66209f

if ! dpkg --print-foreign-architectures | grep -qx amd64
then
    sudo dpkg --add-architecture amd64
    sudo DEBIAN_FRONTEND=noninteractive apt-get update -qq
    sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq qemu-user-binfmt libc6:amd64 >/dev/null
    sudo systemctl restart systemd-binfmt
fi

if [ ! -x /opt/mingw-xp/bin/i686-w64-mingw32-g++ ]
then
    work=$(mktemp -d)
    curl -fsSL -o "$work/mingw.tar.zst" "$MINGW_XP_URL"
    echo "$MINGW_XP_SHA256  $work/mingw.tar.zst" | sha256sum -c --quiet
    tar --zstd -xf "$work/mingw.tar.zst" -C "$work"

    # The archive is split into packages meant to be overlay-mounted on /usr/local; one merged copy works the same.
    sudo mkdir -p /opt/mingw-xp
    for package in binutils crt-target gcc gcc-lib headers mcfgthread winpthreads
    do
        sudo cp -a "$work"/*/AAB/$package/usr/local/. /opt/mingw-xp/
    done
    rm -rf "$work"
fi

sudo tee /opt/mingw-xp/toolchain.cmake >/dev/null <<'TOOLCHAIN'
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_C_COMPILER /opt/mingw-xp/bin/i686-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER /opt/mingw-xp/bin/i686-w64-mingw32-g++)
set(CMAKE_RC_COMPILER /opt/mingw-xp/bin/i686-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /opt/mingw-xp)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
TOOLCHAIN

/opt/mingw-xp/bin/i686-w64-mingw32-g++ --version | head -1

#-----------------------------------------------------------------------------------------------------------------------
