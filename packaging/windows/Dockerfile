FROM --platform=linux/amd64 debian:trixie-slim
RUN apt-get update \
  && apt-get install -y --no-install-recommends ca-certificates \
  && rm -rf /var/lib/apt/lists/*
ADD --checksum=sha256:8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d https://apt.llvm.org/llvm-snapshot.gpg.key /etc/apt/keyrings/llvm.asc
ARG PACKAGES=""
RUN chmod 644 /etc/apt/keyrings/llvm.asc \
  && echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] https://apt.llvm.org/trixie/ llvm-toolchain-trixie-23 main" > /etc/apt/sources.list.d/llvm.list \
  && apt-get update \
  && apt-get install -y --no-install-recommends \
    clang-23 cmake ninja-build imagemagick \
    gcc-mingw-w64-x86-64-win32 g++-mingw-w64-x86-64-win32 \
    wine wine64 libvulkan1 mesa-vulkan-drivers xvfb xauth $PACKAGES \
  && rm -rf /var/lib/apt/lists/*
ENV WINEPREFIX=/opt/wine WINEDEBUG=-all
RUN xvfb-run wineboot --init && wineserver --wait
WORKDIR /game
