# TOLOS — shared virtual pet game

TOLOS is a shared virtual pet game for two people, built around a cosy
multi-room home and a persistent mascot. The ESP32-S3 handheld is the initial
hardware target. The desktop SDL2 simulator is a development tool, and the
portable C++ game core is intended for reuse on future platforms. A standalone
mobile app is a later goal; it is not implemented here.

## Current state

The repository contains the SDL2 simulator, shared local game, host tests,
asset-packing tool, and ESP32-S3 firmware foundation. The simulator uses a
480×320 logical framebuffer. D7 (SPACE feed), D8 (multiple dirty rectangles),
and D9 (strict CLI parser) are present. See [`docs/PROGRESS.md`](docs/PROGRESS.md)
for milestone status and verification notes.

## Build and test

The Windows host build uses w64devkit GCC and SDL2 MinGW under `.tools/`.
Run from the repository root with the bundled tools available in `PATH`:

```sh
make
make test
```

`make` builds `build/pocket-pal.exe`; `make test` builds and runs the host test
suite without opening an SDL window. The firmware build is separate:

```sh
cd firmware
platformio run -e esp32s3
```

The Makefile does not track header dependencies. Rebuild cleanly after header
changes, but note that `make clean` deletes both `build/` and `shots/`; preserve
captures first. See [`docs/verification.md`](docs/verification.md) for detailed
build, CLI, controls and manual verification instructions.

## Run

```sh
# Windowed simulator: room 0 is living.
build/pocket-pal.exe --profile a --room 0

# Explicit headless PNG capture.
build/pocket-pal.exe --profile a --shot shots/a.png --frames 150 --debug

# Headless simulation without a PNG; use a separate save directory if desired.
build/pocket-pal.exe --headless --profile verify --save save/verify --frames 90
```

The parser also supports `--help`, `--profile`, `--save`, `--shots`, `--shot`,
`--headless`, `--frames`, `--room`, `--scale`, `--tap`, `--debug`, and
`--offline`. Exact validation and defaults are in the verification guide.

## Controls

- Left click: tap on release; move on floor, use furniture, enter doors, or
  cuddle directly when tapping the pet.
- Hold left click for over 450 ms or right click: long press.
- `1`–`4`: choose a room; `[` / `]`: previous / next room.
- `SPACE`: feed; `P`: lock/wake; `F1`: debug overlay; `F2`: online/offline;
  `F5`: debug-weaken needs; `F12`: screenshot; `ESC`: exit.

## Repository layout

- `shared/`: portable game, graphics, local server model and platform APIs.
- `sim/`: SDL2 window, CLI parser, input and screenshot presenter.
- `firmware/`: ESP32-S3 / PlatformIO target and hardware platform services.
- `tests/`: host tests.
- `docs/`: architecture, protocol, assets, progress and verification.
- `tools/`: asset packer.

## Current planned work

The C++ `.pak` loader, furniture placement, messages/activity history and
day/night tint remain future local-game work. Multiplayer is a later phase.
The firmware still needs display and touch drivers. Preserve original TOLOS
art and mechanics; do not add step counting, accelerometers or physical-
activity rewards. CatWalk egg is a technical learning reference only.
