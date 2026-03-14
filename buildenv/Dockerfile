# Phantom OS — cross toolchain for x86_64-elf (Stage 1)
# TARGET = x86_64-elf, PREFIX = /usr/local/cross

FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive
ENV TARGET=x86_64-elf
ENV PREFIX=/usr/local/cross
ENV PATH="${PREFIX}/bin:${PATH}"

# Versions (pin for reproducible builds)
ARG BINUTILS_VER=2.42
ARG GCC_VER=13.2.0

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    bison \
    flex \
    libgmp3-dev \
    libmpc-dev \
    libmpfr-dev \
    texinfo \
    wget \
    ca-certificates \
    nasm \
    qemu-system-x86 \
    && rm -rf /var/lib/apt/lists/*
# Jammy: no package qemu-system-x86_64 — qemu-system-x86 ships qemu-system-x86_64

# If libgmp3-dev is unavailable on your image, replace with: libgmp-dev

WORKDIR /tmp/cross-build

# --- binutils ---
RUN wget -q https://ftp.gnu.org/gnu/binutils/binutils-${BINUTILS_VER}.tar.xz \
    && tar xf binutils-${BINUTILS_VER}.tar.xz \
    && mkdir build-binutils && cd build-binutils \
    && ../binutils-${BINUTILS_VER}/configure \
        --target=${TARGET} \
        --prefix=${PREFIX} \
        --with-sysroot \
        --disable-nls \
        --disable-werror \
    && make -j$(nproc) \
    && make install \
    && cd /tmp/cross-build && rm -rf build-binutils binutils-${BINUTILS_VER}*

# --- gcc (C only) ---
RUN wget -q https://ftp.gnu.org/gnu/gcc/gcc-${GCC_VER}/gcc-${GCC_VER}.tar.xz \
    && tar xf gcc-${GCC_VER}.tar.xz \
    && cd gcc-${GCC_VER} && ./contrib/download_prerequisites && cd .. \
    && mkdir build-gcc && cd build-gcc \
    && ../gcc-${GCC_VER}/configure \
        --target=${TARGET} \
        --prefix=${PREFIX} \
        --disable-nls \
        --enable-languages=c \
        --without-headers \
        --disable-shared \
        --disable-threads \
        --disable-libatomic \
        --disable-libgomp \
        --disable-libquadmath \
        --disable-libssp \
        --disable-libvtv \
        --disable-libstdcxx \
    && make -j$(nproc) all-gcc all-target-libgcc \
    && make install-gcc install-target-libgcc \
    && cd /tmp/cross-build && rm -rf build-gcc gcc-${GCC_VER}*

WORKDIR /work
RUN rm -rf /tmp/cross-build \
    && ${PREFIX}/bin/${TARGET}-gcc --version \
    && ${PREFIX}/bin/${TARGET}-ld --version

CMD ["/bin/bash"]
