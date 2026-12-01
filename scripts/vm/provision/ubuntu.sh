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
# Windows cross compilers
#
# mingw-lite's GCC builds: msvcrt and winpthreads, with runtime libraries that only call APIs the target Windows has.
# Their tools are x86_64 Linux binaries, so on arm64 they run under qemu-user. The headers default to the Windows 10 API
# level, so each toolchain file sets _WIN32_WINNT to its target.
#-----------------------------------------------------------------------------------------------------------------------

MINGW_RELEASE=https://github.com/redpanda-cpp/mingw-lite/releases/download/16.2.0-r1

if ! dpkg --print-foreign-architectures | grep -qx amd64
then
    sudo dpkg --add-architecture amd64
    sudo DEBIAN_FRONTEND=noninteractive apt-get update -qq
    sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq qemu-user-binfmt libc6:amd64 >/dev/null
    sudo systemctl restart systemd-binfmt
fi

# install_mingw <dir> <archive> <sha256> <processor> <target triple> <_WIN32_WINNT>
install_mingw()
{
    local dir=$1 archive=$2 sha256=$3 processor=$4 triple=$5 winnt=$6

    if [ ! -x "$dir/bin/$triple-g++" ]
    then
        local work
        work=$(mktemp -d)
        curl -fsSL -o "$work/mingw.tar.zst" "$MINGW_RELEASE/$archive"
        echo "$sha256  $work/mingw.tar.zst" | sha256sum -c --quiet
        tar --zstd -xf "$work/mingw.tar.zst" -C "$work"

        # The archive is split into packages meant to be overlay-mounted on /usr/local; one merged copy works the same.
        sudo mkdir -p "$dir"
        for package in binutils crt-target gcc gcc-lib headers mcfgthread winpthreads
        do
            sudo cp -a "$work"/*/AAB/$package/usr/local/. "$dir/"
        done
        rm -rf "$work"
    fi

    sudo tee "$dir/toolchain.cmake" >/dev/null <<TOOLCHAIN
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR $processor)
set(CMAKE_C_COMPILER $dir/bin/$triple-gcc)
set(CMAKE_CXX_COMPILER $dir/bin/$triple-g++)
set(CMAKE_RC_COMPILER $dir/bin/$triple-windres)
set(CMAKE_C_FLAGS_INIT -D_WIN32_WINNT=$winnt)
set(CMAKE_CXX_FLAGS_INIT -D_WIN32_WINNT=$winnt)
set(CMAKE_FIND_ROOT_PATH $dir)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
TOOLCHAIN

    "$dir/bin/$triple-g++" --version | head -1
}

install_mingw /opt/mingw-xp x-mingw32-msvcrt_win2000-16.2.0-r1.tar.zst \
    10e67c011f0417e355c2d62ac1d888a639b41c54385e4e4cc5f2324ccb66209f i686 i686-w64-mingw32 0x0501
install_mingw /opt/mingw-win7 x-mingw64-msvcrt-16.2.0-r1.tar.zst \
    16c9c4f5e2e65012db4e6a72a25332ceef90145262af466d1d54325aec086da4 x86_64 x86_64-w64-mingw32 0x0601

#-----------------------------------------------------------------------------------------------------------------------
