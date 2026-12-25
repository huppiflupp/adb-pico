FROM docker.io/library/debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib cmake ninja-build python3 git ca-certificates build-essential pkg-config libusb-1.0-0-dev && rm -rf /var/lib/apt/lists/*
RUN git clone --depth 1 -b 2.2.0 https://github.com/raspberrypi/pico-sdk /sdk && cd /sdk && git submodule update --init --depth 1 lib/tinyusb
ENV PICO_SDK_PATH=/sdk
