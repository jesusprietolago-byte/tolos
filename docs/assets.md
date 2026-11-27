# Assets

## Rule

The device and the visualizer never decode PNG, JPEG or GIF at runtime. All
art is converted offline by `tools/pack_assets.py` into `.pak` files that are
loaded as raw indexed data.

## Pipeline

```
Aseprite / LibreSprite / Tiled
        | export PNG sheet
        v
tools/pack_assets.py  ->  8-bit indexed .pak  ->  LittleFS / flash
```

## .pak format (v1)

Little-endian.

| Field | Type | Notes |
|---|---|---|
| magic | 4 bytes | `PPAK` |
| version | u16 | 1 |
| tileW | u16 | 16 |
| tileH | u16 | 16 |
| tileCount | u32 | |
| paletteCount | u16 | <= 256 |
| palette | paletteCount * u16 | RGB565 |
| tiles | tileCount * tileW * tileH bytes | u8 palette indices |

Index 0 is always the transparent colour (magenta, `0xF81F`).

## Commands

```sh
make gen-test-asset   # create assets/test_sheet.png
make pack            # pack assets/tiles.png -> assets/tiles.pak
python tools/pack_assets.py --check assets/tiles.pak
```

## Not yet wired

The C++ loader that reads `.pak` into `Tileset`/`Sprite` is a Phase A1 task.
Today the renderer uses procedurally generated tiles and sprites.
