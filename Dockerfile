FROM --platform=linux/amd64 ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive
ENV PS3DEV=/ps3dev
ENV PSL1GHT=/ps3dev
ENV PATH="${PS3DEV}/bin:${PS3DEV}/ppu/bin:${PS3DEV}/spu/bin:${PATH}"

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    curl \
    make \
    python3 \
    python3-pip \
    && rm -rf /var/lib/apt/lists/*

# Unduh prebuilt PS3 Toolchain + PSL1GHT agar proses build cepat (< 1 menit)
RUN mkdir -p /ps3dev && \
    curl -sL https://github.com/bucanero/ps3toolchain/releases/download/ubuntu-latest-fad3b5fb/ps3dev-ubuntu-latest-2020-08-31.tar.gz \
    | tar xz -C /

WORKDIR /src
CMD ["make", "clean", "pkg"]
