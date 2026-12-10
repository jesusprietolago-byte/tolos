# Architecture

## Render loop

1. On the initial render and after a room change, `Room::bake()` paints the
   static room layer into `roomLayer_` (PSRAM on device, heap here).
2. Each frame: restore the previous and current mascot areas (expanded by 1 px)
   and any changed HUD, toast, or debug panel from `roomLayer_`.
3. Draw mascot, HUD, toast and debug overlay on top of the restored regions.
4. `Framebuffer` tracks up to four fixed dirty rectangles without per-frame
   allocation. Overlapping regions merge; edge-adjacent regions merge when
   their bounding-box area adds no more than 25% over the combined input area.
   If all slots are occupied, the incoming region expands the existing slot
   with the least added area. Normalization keeps all changed pixels covered.
5. SDL uploads each dirty rectangle separately. `dirty()` remains the bounding
   envelope for compatible consumers, including the firmware diagnostic log.
6. Clear dirty tracking before the next render pass.

The actual number and area of dirty rectangles depends on what changed that
frame. The host test suite measures summed rectangle area against the envelope;
do not treat the old single-rectangle estimate as representative of every
frame.

## Modules

See `AGENTS.md`. `shared/` is platform-neutral. `sim/` contains the SDL2
presenter and its independent CLI parser. `tests/` exercises shared code and
the CLI startup adapter without opening an SDL window.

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
