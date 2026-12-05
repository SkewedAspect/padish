#-----------------------------------------------------------------------------------------------------------------------
# padish Linux build environment
#
# Ubuntu 22.04, so the binary needs nothing newer than its glibc 2.35. padish needs CMake 3.28 or newer and 22.04 has
# 3.22, so CMake comes from Kitware's release instead.
#-----------------------------------------------------------------------------------------------------------------------

FROM ubuntu:22.04

ARG TARGETARCH

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential ca-certificates ccache curl libgtk-3-dev ninja-build pkg-config \
    && rm -rf /var/lib/apt/lists/*

RUN case "$TARGETARCH" in \
        amd64) arch=x86_64; sum=81f0d5b0960fb6adc8197030ffc827fba937640d51e73e39e0e9e40d88c66f6f ;; \
        arm64) arch=aarch64; sum=0c8447e7bba9701467b5ac6155d157aa9e309e71af4981f78bd4b9176107f553 ;; \
        *) echo "No CMake build for $TARGETARCH" >&2; exit 1 ;; \
    esac \
    && curl -fsSL -o /tmp/cmake.tar.gz \
        "https://github.com/Kitware/CMake/releases/download/v4.5.0/cmake-4.5.0-linux-$arch.tar.gz" \
    && echo "$sum  /tmp/cmake.tar.gz" | sha256sum -c - \
    && tar -xzf /tmp/cmake.tar.gz -C /opt \
    && ln -s /opt/cmake-4.5.0-linux-$arch/bin/* /usr/local/bin/ \
    && rm /tmp/cmake.tar.gz

#-----------------------------------------------------------------------------------------------------------------------
