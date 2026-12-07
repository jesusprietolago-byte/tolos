# Architecture

## Render loop

1. `Room::bake()` paints the static room layer once into `roomLayer_` (PSRAM on
   device, heap here).
2. Each frame: compute dirty = previous mascot rect ∪ current mascot rect
   (expanded 1 px) ∪ HUD (if changed) ∪ toast ∪ debug.
3. Restore that region from `roomLayer_` into the framebuffer.
4. Draw mascot, HUD, toast, debug on top.
5. Upload only `fb.dirty()` to the display.
6. Clear dirty.

Typical dirty region: ~27×28 = 1.5 KB, i.e. ~45 KB/s at 30 FPS, well inside
the SPI budget (10 MB/s at 80 MHz).

## Modules

See `AGENTS.md`. `shared/` is platform-neutral. `sim/` is the SDL2 presenter.
`tests/` links shared only.

## Memory budget (device)

- Internal SRAM 512 KB: WiFi/lwIP ~60, mbedTLS ~50, FreeRTOS ~20, JSON ~16,
  game logic ~40, DMA bounce ~16, stacks ~24 → ~230 used.
- PSRAM 8 MB: framebuffer 300, static layer 300, tileset 64-256, sprites ~256
  → ~1.1 MB used.
- Flash 16 MB: nvs 32, otadata 8, app0/app1 4+4, LittleFS ~7.

## Fake server contract

```
act(actionId, type) -> { ok, seq, code? }
sync() -> { now, cursor, needs, events }
```

`LocalServer` persists to `<save>/<profile>.sav` (key=value). Idempotent by
action id (recent 64). Lazy away-decay on load: 0.25 grace multiplier, 24 h cap,
floor 15, pet never dies.

## Multiplayer (Phase B)

Two windows with two accounts, Supabase Cloud, polling 5 s active / 15 s idle,
delta cursor, offline JSONL queue, idempotent `client_action_id`. Realtime is a
phase-2 option only.

## Shell

Two-part OpenSCAD, printed by a service. Not implemented yet (Phase E).

## Platform abstraction (A0.2)

`shared/platform/platform.h` declares `PlatformServices` (function pointers for
`nowSeconds`, `readFile`, `writeFile`) plus `pp::allocLarge`/`pp::freeLarge`.
`LocalServer` and `Framebuffer` use these instead of `std::chrono`/`std::filesystem`
or raw `new[]`. Host defaults live in `shared/platform/default.cpp`; device builds
provide their own (PSRAM, RTC, LittleFS) and call `pp::setPlatform()`.
