FROM ubuntu:22.04@sha256:b000e69a50ff940390233025e7a337fb8469b509e2334fa4d018ac30f3e18cdb
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    ca-certificates clang cmake curl desktop-file-utils git ninja-build pkg-config squashfs-tools \
    libasound2-dev libfontconfig1-dev libfreetype6-dev libgl1-mesa-dev libjack-jackd2-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
    xauth xvfb xdotool x11-utils openbox weston xwayland strace imagemagick \
    && rm -rf /var/lib/apt/lists/*
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends g++-12 file libxss1 patchelf python3 \
    && rm -rf /var/lib/apt/lists/*
