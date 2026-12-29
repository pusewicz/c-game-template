FROM fedora:44
RUN dnf install -y --setopt=install_weak_deps=False mingw64-gcc mingw64-winpthreads-static ninja-build && dnf clean all
WORKDIR /game
