#!/usr/bin/env bash
# Sourced by release scripts. Keep the builder and source archive on this pin.
fluidsynth_revision=8a76c4f8c1cfa1476bbb3106dbfae5a6fc047fff
fluidsynth_version=2.4.4
fluidsynth_archive_sha=0c164d76c5f7496346943e79bbb799ac875da0fc8d3dd87afcd68b036a2855d1
fluidsynth_archive=${SIMPLEDAW_FLUIDSYNTH_ARCHIVE:-/opt/simpledaw/fluidsynth.tar.gz}

verify_fluidsynth_archive() {
    printf '%s  %s\n' "$fluidsynth_archive_sha" "$fluidsynth_archive" | sha256sum -c --status
}
