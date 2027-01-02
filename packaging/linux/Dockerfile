FROM --platform=linux/amd64 registry.gitlab.steamos.cloud/steamrt/steamrt4/sdk:4.0.20261110.268882@sha256:e40be07386a331aac273d901786891f53e335b0b999e3168b8b79d9032ec76a8
ADD --checksum=sha256:8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d https://apt.llvm.org/llvm-snapshot.gpg.key /etc/apt/keyrings/llvm.asc
ARG PACKAGES=""
RUN chmod 644 /etc/apt/keyrings/llvm.asc \
  && echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] https://apt.llvm.org/trixie/ llvm-toolchain-trixie-23 main" > /etc/apt/sources.list.d/llvm.list \
  && apt-get update \
  && apt-get install -y --no-install-recommends \
    clang-23 llvm-23 libclang-rt-23-dev ninja-build rake mesa-vulkan-drivers vulkan-validationlayers $PACKAGES \
  && rm -rf /var/lib/apt/lists/*
WORKDIR /game
