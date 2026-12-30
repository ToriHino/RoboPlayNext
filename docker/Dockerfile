
FROM debian:bookworm-slim

ARG SDCC_VERSION=4.6.0
ARG HEX2BIN_VERSION=2.0

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    make \
    git \
    python3 \
    wget \
    bzip2 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Install SDCC 4.6.0
RUN wget -O /tmp/sdcc.tar.bz2 \
    "https://downloads.sourceforge.net/project/sdcc/sdcc-linux-amd64/${SDCC_VERSION}/sdcc-${SDCC_VERSION}-amd64-unknown-linux2.5.tar.bz2" \
    && mkdir -p /opt/sdcc \
    && tar -xjf /tmp/sdcc.tar.bz2 -C /opt/sdcc --strip-components=1 \
    && rm /tmp/sdcc.tar.bz2

# Build and install Hex2bin 2.0
RUN wget -O /tmp/hex2bin.tar.bz2 \
    "https://downloads.sourceforge.net/project/hex2bin/hex2bin/Hex2bin-${HEX2BIN_VERSION}.tar.bz2" \
    && echo "40d87c84b69384af82e25ec01bfc907ba5d159ab4baaed4d06e8ca4ebf9a88a4  /tmp/hex2bin.tar.bz2" | sha256sum -c - \
    && mkdir -p /tmp/hex2bin-src \
    && tar -xjf /tmp/hex2bin.tar.bz2 \
        -C /tmp/hex2bin-src \
        --strip-components=1 \
    && make -C /tmp/hex2bin-src \
    && install -m 0755 /tmp/hex2bin-src/hex2bin /usr/local/bin/hex2bin \
    && rm -rf /tmp/hex2bin-src /tmp/hex2bin.tar.bz2

ENV PATH="/opt/sdcc/bin:${PATH}"

WORKDIR /workspace

CMD ["/bin/bash"]

