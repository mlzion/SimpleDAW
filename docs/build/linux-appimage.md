# SimpleDAW v0.26.3 Linux AppImage

The owner-test build targets Linux x86-64. It uses the Ubuntu 22.04 user-space baseline (glibc 2.35) with generic x86-64 instructions. It runs in an X11 session or through XWayland in a Wayland session.

## Install and launch

Save the AppImage and its checksum in a user-owned directory. In that directory, run:

```sh
sha256sum -c SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage.sha256
chmod u+x SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage
./SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage
```

The AppImage can also be launched using its absolute path from another working directory. It includes the ten drum WAVs, their licence, an icon and desktop metadata. Startup requires a working X11 display. On a KDE Plasma Wayland session that display comes from XWayland. Keep the AppImage on a filesystem that permits execution.

The type-2 runtime normally mounts the image using the host kernel’s FUSE device and the `fusermount` helper. If mounting fails, use the built-in extract-and-run mode. It needs executable temporary storage and enough free space to extract the image.

```sh
APPIMAGE_EXTRACT_AND_RUN=1 /absolute/path/SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage
```

To keep a reusable extraction, open a terminal in an empty user-owned directory and run:

```sh
/absolute/path/SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage --appimage-extract
./squashfs-root/AppRun
```

Both fallback modes work with no FUSE device and require no development packages or administrator privileges. Removal consists of deleting the AppImage or extracted directory. Tracktion settings and temporary data remain under `$HOME/.config/SimpleDAW`. Window and panel preferences use `$HOME/.SimpleDAW/SimpleDAW.settings`. Save projects and their media to a writable folder you choose. Projects refer to bundled drum samples by library name, so moving the AppImage or extracting it again does not invalidate those references.

## Audio and MIDI

Select **Options → Audio and MIDI Devices** to choose the ALSA input and output for the interface and enable the MIDI controller. Choose **ALSA HW** for direct hardware or **ALSA** for configured PCMs. Use the direct USB hardware device for the channel isolation check. The device dialog presents input and output enablement in stereo pairs. With a fresh Tracktion configuration, the track Inspector offers its wave input routes individually when the selected device exposes them. Confirm both routes and their recorded signals on the owner interface. The **Refresh Devices** button rescans devices.

This corrective AppImage uses the host ALSA library with the host's matching configuration and PCM modules. It also loads the host JACK provider at runtime when available, including the PipeWire JACK compatibility library. PipeWire can expose ALSA PCMs through the host configuration. Use the Audio Device Type chooser to select ALSA HW, ALSA or JACK. The JACK server determines its sample rate and buffer size. A running JACK server is needed only for JACK operation. Linux project and media dialogs use JUCE's internal chooser.

## Rebuild and verify

Run these commands on an x86-64 Docker host from a clean packaging checkout. The two images are separate so the runtime test installs only display and test utilities. The build tool fetch and initial source checkout need network access. The application and packaged smoke tests run offline.

```sh
repo=$(pwd)
work=$(mktemp -d)
docker build --platform linux/amd64 -t simpledaw-l0-build \
  -f scripts/linux/Dockerfile scripts/linux
./scripts/linux/fetch-tools.sh "$work/tools"
docker run --rm --platform linux/amd64 \
  -v "$repo:/src:ro" -v "$work:/work" simpledaw-l0-build bash -ec '
    git config --global --add safe.directory /src
    /src/scripts/linux/build.sh /work/build
    /src/scripts/linux/package.sh /work/build /work/tools /work/dist
    /src/scripts/linux/archive-source.sh /work/build/_deps/juce-src /work/build/_deps/tracktion-src /work/dist
  '
docker build --platform linux/amd64 -t simpledaw-l0-test \
  -f scripts/linux/RuntimeTest.Dockerfile scripts/linux
image=SimpleDAW-v0.26.3-Linux-x86_64-L0-CB2.AppImage
for session in x11 xwayland; do
  docker run --rm --network none --read-only --tmpfs /tmp:rw,exec,mode=1777 \
    -v "$work/dist/$image:/test.AppImage:ro" \
    -v "$repo/scripts/linux:/checks:ro" simpledaw-l0-test \
    bash -ec '
      install -d -m1777 /tmp/.X11-unix
      install -m755 /checks/verify.sh /tmp/verify.sh
      install -m644 /checks/verify-audio.py /checks/verify-chooser.py /tmp/
      install -m755 /test.AppImage /tmp/test.AppImage
      if [ "$1" = x11 ]; then
        exec runuser -u nobody -- xvfb-run -a -s "-screen 0 1600x1000x24" /tmp/verify.sh /tmp/test.AppImage x11
      fi
      exec runuser -u nobody -- /tmp/verify.sh /tmp/test.AppImage xwayland
    ' _ "$session"
done
```

On hosts with a rootful Docker daemon, make the output directory user-writable or run the build container with your UID and GID and a writable `HOME`. The Linux AppImage workflow uploads the build and corresponding source as one artifact. On draft PR #32, applying the `run-linux-appimage` label starts the workflow.

The scripts pin JUCE and Tracktion through CMake and check the AppImage tools by SHA-256. The scripts use appimagetool 1.9.1 and type-2 runtime 20251108 from tagged upstream releases. Cache the checksum-verified binaries for builds without tool downloads. Ubuntu base image digests are pinned. APT packages resolve against the Ubuntu update repositories, so rebuilding at a later date can produce different bytes.

The matching source archive contains the exact SimpleDAW, JUCE and Tracktion trees, including the patches applied by SimpleDAW at configure time. To rebuild and test with the archived dependency sources, extract the archive and run the following inside the Ubuntu 22.04 build image:

```sh
./SimpleDAW/scripts/linux/build.sh ./build \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    "-DFETCHCONTENT_SOURCE_DIR_JUCE=$PWD/JUCE" \
    "-DFETCHCONTENT_SOURCE_DIR_TRACKTION=$PWD/Tracktion"
```

The AppImage contains the corresponding SimpleDAW commit and a package-version and licence inventory under `usr/share/doc`. Keep the matching source archive and notices with any redistributed binary. [Licensing notes](../licensing.md)
