# CardputerZero Display Mirror

A small user service that mirrors the built-in CardputerZero 320x170
framebuffer to the external 320x240 ILI9341 display.

The internal frame is copied at native resolution and centered:

```text
external y = 35 + internal y
```

No scaling or cropping is applied. The top and bottom 35-pixel regions remain
black.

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

## M8C Coexistence

The M8C application owns the external display directly. Stop this service before
starting M8C:

```sh
systemctl --user stop cardputer-display-mirror.service
```

Restart it after M8C exits:

```sh
systemctl --user start cardputer-display-mirror.service
```

The display and GPIO drivers are adapted from `m8c-cardputerzero` and retain the
MIT licensing and attribution from that project.
