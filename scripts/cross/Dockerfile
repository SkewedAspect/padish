#-----------------------------------------------------------------------------------------------------------------------
# padish Windows cross compilers
#
# Ubuntu with CMake, Ninja and the compilers for every Windows target padish runs on. The toolchain files in
# /opt/toolchains pick one: xp.cmake, win7.cmake, x64.cmake (Windows 10 and later), arm64.cmake (Windows 11 ARM).
#-----------------------------------------------------------------------------------------------------------------------

FROM ubuntu:26.04

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates cmake curl ninja-build xz-utils zstd \
    && rm -rf /var/lib/apt/lists/*

COPY installToolchains.sh /tmp/
RUN bash /tmp/installToolchains.sh && rm /tmp/installToolchains.sh

COPY toolchains/ /opt/toolchains/

#-----------------------------------------------------------------------------------------------------------------------
