# Pocket Pal — shared virtual pet handheld

Two identical handheld devices sharing one persistent online world: a cosy
top-down pixel-art house with a shared mascot, rooms, furniture, a garden, a
shared inventory, private messages and an activity history.

This repository is the **visualizer-first** development platform. Everything
runs on a 480×320 SDL2 window on Windows today; the same C++ code compiles for
the ESP32-S3 firmware target once the hardware arrives. No hardware has been
bought yet.

Current status: Phase A0 (visualizer + local game). First playable build is
targeted at ~3 weeks in. Cloud cost: EUR 0 (Supabase free tier).

## Build

Toolchain: w64devkit (GCC 16.2) + SDL2 2.32 MinGW dev package. Both are
expected under `.tools/` (see `Makefile`).

```sh
make            # builds build/pocket-pal.exe
make test       # builds and runs the host test suite (no SDL needed)
make clean
```

## Run

```sh
# Two windows, two save slots — the "two devices" test setup
build/pocket-pal.exe --profile a --room 0
build/pocket-pal.exe --profile b --room 0

# Headless screenshot (useful for AI review)
build/pocket-pal.exe --profile a --shot shots/a.png --frames 150 --room 0 --debug

# Headless taps (frame 10)
build/pocket-pal.exe --profile a --room 2 --tap 314,239 --shot shots/feed.png --frames 300
```

Options: `--profile a|b`, `--room 0..3`, `--scale N`, `--tap X,Y`, `--debug`,
`--headless`, `--shot PATH`, `--frames N`, `--offline`.

## Controls

- Left click: tap (move mascot, use furniture, open door).
- Right click / long press: action menu / pet the mascot.
- `1`–`4`: jump to living / bedroom / kitchen / garden.
- `[` `]`: previous / next room.
- `Space`: feed the mascot.
- `P`: lock / wake.
- `F1`: debug overlay.
- `F2`: toggle online / offline.
- `F5`: drain needs (debug).
- `F12`: screenshot PNG.
- `Esc`: quit.

## Layout

```
shared/
  core/       types, rect/point, RGB565 helpers
  gfx/        framebuffer, tileset, tilemap, sprite, font
  game/       room, path, pet, needs, world
  net/        fake local server (Supabase-shaped)
sim/
  main.cpp    SDL2 presenter + input + screenshot
tests/
  test_main.cpp
docs/
  architecture.md, protocol.md
tools/        (asset packer, pending)
```

## What is NOT in this repo yet

- Asset packer (`tools/pack_assets.py`) — Phase A0.
- Firmware target (PlatformIO) — Phase C.
- Shell / OpenSCAD — Phase E.

## Rules of the project

- No hardware prototypes. The visualizer is the test platform.
- No soldering, no 3D printer; printed shell via a service.
- Touch-only controls; only the onboard PWR button is physical.
- Server-authoritative state; the pet never dies and never suffers from
  device absence.
- Original art only. No copyrighted characters.
- Cloud: Supabase free tier only. No self-hosting.
