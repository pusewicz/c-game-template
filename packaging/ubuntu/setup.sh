#!/bin/sh
set -eu

LLVM=23
RELEASE=$(. /etc/os-release && echo "$VERSION_CODENAME")
KEY=8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates curl
curl -fsSL -o /tmp/llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key
echo "$KEY  /tmp/llvm.asc" | sha256sum --check --quiet
install -D -m 644 /tmp/llvm.asc /etc/apt/keyrings/llvm.asc
echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] https://apt.llvm.org/$RELEASE/ llvm-toolchain-$RELEASE-$LLVM main" \
  > /etc/apt/sources.list.d/llvm.list
apt-get update -qq
apt-get install -y -qq --no-install-recommends \
  "clang-$LLVM" "llvm-$LLVM" "libclang-rt-$LLVM-dev" "clang-tidy-$LLVM" "clang-tools-$LLVM" "clang-format-$LLVM" \
  build-essential cmake git ninja-build pkg-config rake ruby zip unzip \
  mesa-vulkan-drivers vulkan-validationlayers xvfb xauth \
  libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev libwayland-dev libdecor-0-dev libxkbcommon-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
  libdrm-dev libgbm-dev libgl1-mesa-dev libegl1-mesa-dev libgles2-mesa-dev "$@"
