#!/bin/sh
set -eu

LLVM=23
RELEASE=$(. /etc/os-release && echo "$VERSION_CODENAME")
KEY=8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d

export DEBIAN_FRONTEND=noninteractive
export NEEDRESTART_SUSPEND=1

retry() {
  for attempt in 1 2 3; do
    echo "Attempt $attempt: $*"
    timeout --kill-after=10 240 "$@" && return
  done
  echo "This failed three times: $*" >&2
  return 1
}

install_packages() {
  retry apt-get install -y -qq --no-install-recommends --download-only "$@"
  apt-get install -y -qq --no-install-recommends "$@"
}

retry apt-get update -qq
install_packages ca-certificates curl
retry curl -fsSL --connect-timeout 20 --max-time 60 -o /tmp/llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key
echo "$KEY  /tmp/llvm.asc" | sha256sum --check --quiet
install -D -m 644 /tmp/llvm.asc /etc/apt/keyrings/llvm.asc
echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] https://apt.llvm.org/$RELEASE/ llvm-toolchain-$RELEASE-$LLVM main" \
  > /etc/apt/sources.list.d/llvm.list
retry apt-get update -qq
install_packages \
  "clang-$LLVM" "llvm-$LLVM" "libclang-rt-$LLVM-dev" "clang-tidy-$LLVM" "clang-tools-$LLVM" "clang-format-$LLVM" \
  build-essential cmake git ninja-build pkg-config rake ruby ruby-minitest zip unzip \
  mesa-vulkan-drivers vulkan-validationlayers xvfb xauth \
  libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev libwayland-dev libdecor-0-dev libxkbcommon-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
  libdrm-dev libgbm-dev libgl1-mesa-dev libegl1-mesa-dev libgles2-mesa-dev "$@"
