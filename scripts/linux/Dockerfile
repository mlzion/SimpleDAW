FROM mirror.gcr.io/library/ubuntu:22.04@sha256:b000e69a50ff940390233025e7a337fb8469b509e2334fa4d018ac30f3e18cdb
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    ca-certificates make clang cmake curl desktop-file-utils git ninja-build pkg-config squashfs-tools \
    libasound2-dev libfontconfig1-dev libfreetype6-dev libgl1-mesa-dev libjack-jackd2-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
    xauth xvfb xdotool x11-utils openbox weston xwayland strace imagemagick \
    && rm -rf /var/lib/apt/lists/*
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends g++-12 file libxss1 patchelf python3 libglib2.0-dev \
    && rm -rf /var/lib/apt/lists/*

COPY fluidsynth-source.sh /opt/simpledaw/fluidsynth-source.sh
RUN bash -ec 'source /opt/simpledaw/fluidsynth-source.sh; \
    curl -fLS --retry 3 "https://codeload.github.com/FluidSynth/fluidsynth/tar.gz/$fluidsynth_revision" -o "$fluidsynth_archive"; \
    verify_fluidsynth_archive; \
    mkdir /tmp/simpledaw-fluid-source; \
    tar -xzf "$fluidsynth_archive" --strip-components=1 -C /tmp/simpledaw-fluid-source; \
    ln -sf /usr/bin/gcc-12 /usr/local/bin/gcc; ln -sf /usr/bin/gcc-12 /usr/local/bin/cc; \
    ln -sf /usr/bin/g++-12 /usr/local/bin/g++; ln -sf /usr/bin/g++-12 /usr/local/bin/c++; \
    cmake -S /tmp/simpledaw-fluid-source -B /tmp/simpledaw-fluid-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -Denable-libsndfile=OFF -Denable-alsa=OFF -Denable-jack=OFF -Denable-pulseaudio=OFF \
        -Denable-pipewire=OFF -Denable-oss=OFF -Denable-network=OFF -Denable-readline=OFF -Denable-dbus=OFF; \
    cmake --build /tmp/simpledaw-fluid-build --parallel 2; \
    cmake --install /tmp/simpledaw-fluid-build; ldconfig; \
    rm -rf /tmp/simpledaw-fluid-source /tmp/simpledaw-fluid-build'

COPY build-lame.sh /opt/simpledaw/build-lame.sh
RUN bash /opt/simpledaw/build-lame.sh
