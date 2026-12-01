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
