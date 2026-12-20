# TermZero Display Mirror

A small user service that mirrors the built-in CardputerZero 320x170
framebuffer to the external 320x240 ILI9341 display.

The internal frame is copied at native resolution and centered:

```text
external y = 35 + internal y
```

No scaling or cropping is applied. The top and bottom 35-pixel regions remain
black.

The service waits for framebuffer VSYNC and verifies two consecutive snapshots
before presenting a frame. This prevents a partially updated internal frame from
being mirrored. The installed service uses `--fps 60` and a `40 MHz` SPI clock;
the SPI clock can be tuned with `--spi-hz`. Updates covering at least 30 percent
of the screen are rate-limited with `--full-frame-fps` while small updates keep
the normal polling rate.

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Install

```sh
./scripts/install-user.sh
```

Release bundles can include the prebuilt
`build/aarch64/termzero-display-mirror`; the installer then skips compilation
automatically. Source checkouts build it first. Use `--rebuild` to force a new
build.

```sh
./scripts/install-user.sh --rebuild
```

Uninstall with:

```sh
./scripts/uninstall-user.sh
```

Create a redistributable AArch64 archive with:

```sh
./scripts/package-release.sh 0.1.0
```

This produces:

```text
build/release/termzero-display-mirror-0.1.0-linux-aarch64.tar.gz
build/release/SHA256SUMS
```

## M8CZ Coexistence

M8CZ owns the external display directly while it is running. Its launcher
records and stops this service before M8CZ starts, then restores it after M8CZ
exits.

For manual debugging, the equivalent commands are:

```sh
systemctl --user stop termzero-display-mirror.service
```

Restart it after M8C exits:

```sh
systemctl --user start termzero-display-mirror.service
```

The display and GPIO drivers are adapted from `m8c-cardputerzero` and retain the
MIT licensing and attribution from that project.
