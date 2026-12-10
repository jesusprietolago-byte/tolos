# TOLOS — Build and verification guide

Run commands from the repository root. The Windows host toolchain is bundled
under `.tools/` (w64devkit GCC and SDL2 MinGW); ensure its `bin` directory is
available to the shell so `make` can be found.

## Build and tests

```sh
make
make test
```

`make` builds `build/pocket-pal.exe` with SDL2. `make test` builds and runs
`build/pocket-pal-tests.exe`; it exercises the host game/CLI logic without
opening an SDL window. Check the command output for the actual check and failure
counts; this guide does not prescribe a count that may become stale.

The Makefile does not generate header dependencies. If a header changes, an
incremental build may leave objects compiled against an older interface. Use a
clean rebuild before relying on results:

```sh
make clean
make
make test
```

**Caution:** `make clean` removes both `build/` and `shots/`. Back up screenshots
you want to keep before running it. Do not use a cached test executable to
claim validation after header changes.

## SDL window and controls

```sh
build/pocket-pal.exe --profile a --room 0
```

The logical framebuffer is 480×320. With the default `--scale 2`, the SDL
window is 960×640. The visualizer is a development tool; it does not define the
future mobile layout or the handheld's physical dimensions.

- Left mouse button: tap on release. Tap open floor to move the pet; tap
  furniture to use/inspect it; tap a door to change room. Tapping the pet
  cuddles it directly and does not send it walking.
- Hold the left mouse button for more than 450 ms: call `longPress()` once.
- Right mouse button: call `longPress()` immediately.
- `1`–`4`: living, bedroom, kitchen, garden. `[` / `]`: previous / next room.
- `SPACE`: feed via `World::feed()`.
- `P`: toggle lock. While locked, tap/long press wakes and does not also perform
  the underlying interaction.
- `F1`: toggle debug overlay; `F2`: toggle online/offline; `F5`: debug-weaken
  needs; `F12`: write the next screenshot under `--shots`.
- `ESC` and the window close button end the SDL loop. The app saves the world
  before normal shutdown.

SDL is required for the window, mouse/key event loop, texture uploads, and
interactive visual checks. To check input, open the window and exercise the
controls above. Automated host tests do not prove that a human input device or
window manager delivers events as expected.

## CLI

```text
pocket-pal [options]
```

| Option | Accepted value / default | Behaviour |
|---|---|---|
| `-h`, `--help` | flag | Print usage and return 0. Parsing stops at the help flag; later tokens are ignored. An invalid token before help remains an error. |
| `--profile NAME` | non-empty string; `a` | Save slot and window title. The parser does not restrict this to `a` or `b`. |
| `--save DIR` | non-empty path; `save` | Save directory. The world is saved on normal shutdown. |
| `--shots DIR` | non-empty path; `shots` | Directory for windowed F12 captures. |
| `--shot PATH` | non-empty path | Explicit headless PNG path; also implies `--headless`. PNG write failure returns 1. |
| `--headless` | flag | Run the fixed-step simulation without an SDL window. Without `--shot`, it writes no PNG, but still saves the world to `--save` on normal completion. |
| `--frames N` | integer `N >= 1`; 0 is rejected | If omitted, headless mode defaults to 90 frames. In window mode, a supplied value exits after N presented frames. |
| `--room N` | integer `0..3`; unspecified means retain the loaded room | Starts in living (`0`), bedroom (`1`), kitchen (`2`) or garden (`3`). |
| `--scale N` | integer `1..4`; default `2` | Window display scale only; maximum window size is 1920×1280. |
| `--tap X,Y` | exactly two base-10 integers; X `0..479`, Y `0..319` | In headless mode, sends one tap at frame index 10. Use at least 11 frames for it to execute. The parser accepts it in window mode too, but the window loop does not apply startup taps. |
| `--debug` | flag | Start with debug overlay in either mode. |
| `--offline` | flag | Start the local `World` disconnected in either mode. Actions queue in memory and replay when toggled online; this is the local server simulation, not a cloud connection. |

Each option may appear once. Unknown/positional arguments, duplicate options,
missing or empty values, malformed integers, integer overflow and out-of-range
values are rejected. Parse errors print a message and usage to stderr and
return 2. Help returns 0. SDL initialization/resource failures and screenshot
write failures return 1. A normal window/headless run returns 0.

Examples:

```sh
# Show parser help; no World is started.
build/pocket-pal.exe --help

# Run headless without creating a PNG (uses a separate save profile).
build/pocket-pal.exe --headless --profile verify --save save/verify --frames 90

# Headless screenshot, initial room, debug overlay and startup tap at frame 10.
build/pocket-pal.exe --shot shots/verify.png --profile verify --save save/verify \
  --room 2 --frames 150 --tap 314,239 --debug

# Windowed offline development session.
build/pocket-pal.exe --profile verify --save save/verify --offline --debug --scale 2
```

Use a dedicated `--save` directory for verification runs if you need to
preserve normal profile saves. `--shot` creates its parent directory as needed.

## Headless checks and screenshots

- `--headless` runs simulation and software framebuffer rendering without SDL
  window initialization. It prints room/pet/sequence and frame metrics.
- `--shot PATH` runs headless and writes exactly to the requested PNG path.
- `--shots DIR` affects windowed F12 screenshots; it does not select a default
  headless output path.
- A clean full visual check of SDL input, window sizing, texture upload and
  presentation requires the SDL window.

The framebuffer tests cover dirty-region behavior without SDL. They do not
replace a manual check of rendering, input, or stale-pixel artifacts in the
window.

## Firmware-specific checks

The ESP32-S3 target is built separately:

```sh
cd firmware
platformio run -e esp32s3
```

This verifies the PlatformIO firmware build, not runtime behavior on hardware.
The current firmware foundation uses shared game code, PSRAM framebuffer,
LittleFS persistence and measured loop timing. Display and touch drivers are
not wired yet, so panel rendering and physical touch cannot currently be
verified on device. The device's onboard PWR button is the only physical
control in scope.
