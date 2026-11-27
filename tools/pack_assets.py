#!/usr/bin/env python3
"""Pack a PNG tile/sprite sheet into the Pocket Pal .pak format.

The device never decodes PNG at runtime. This tool converts a PNG sheet
(magenta = transparent) into an 8-bit indexed .pak file that the firmware and
the visualizer load directly.

Usage:
    python tools/pack_assets.py input.png output.pak [--tile 16]
    python tools/pack_assets.py assets/ output.pak [--tile 16]
    python tools/pack_assets.py --gen-test out.png [--tile 16]
    python tools/pack_assets.py --check file.pak

Format (little-endian):
    magic[4]        "PPAK"
    u16 version     1
    u16 tileW
    u16 tileH
    u32 tileCount
    u16 paletteCount
    palette         paletteCount * u16 (RGB565)
    tiles           tileCount * tileW * tileH bytes (u8 palette indices)
Index 0 is always the transparent colour (magenta, 0xF81F).
"""

import argparse
import glob
import os
import struct
import sys
import zlib

MAGENTA = (255, 0, 255)


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def write_png(path, w, h, rgba):
    """Write an RGBA PNG using only the standard library."""
    raw = bytearray()
    for y in range(h):
        raw.append(0)  # filter: none
        for x in range(w):
            i = (y * w + x) * 4
            raw += bytes(rgba[i:i + 4])
    compressed = zlib.compress(raw, 9)

    def chunk(typ, payload):
        return (struct.pack(">I", len(payload)) + typ + payload +
                struct.pack(">I", zlib.crc32(typ + payload) & 0xFFFFFFFF))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", compressed))
        f.write(chunk(b"IEND", b""))


def read_png(path):
    """Read an 8-bit RGB or RGBA PNG. Returns (w, h, bytearray of RGBA)."""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG: %s" % path)

    pos = 8
    w = h = 0
    bit_depth = 0
    color_type = 0
    idat = b""
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        pos += 4
        typ = data[pos:pos + 4]
        pos += 4
        chunk = data[pos:pos + length]
        pos += length
        pos += 4  # crc
        if typ == b"IHDR":
            w, h, bit_depth, color_type, comp, filt, interlace = \
                struct.unpack(">IIBBBBB", chunk)
        elif typ == b"IDAT":
            idat += chunk
        elif typ == b"IEND":
            break

    if bit_depth != 8:
        raise ValueError("only 8-bit PNGs are supported (got %d)" % bit_depth)
    if color_type not in (2, 6):
        raise ValueError("only RGB/RGBA PNGs are supported (color type %d)"
                         % color_type)
    if interlace != 0:
        raise ValueError("interlaced PNGs are not supported")

    bpp = 3 if color_type == 2 else 4
    stride = w * bpp
    raw = zlib.decompress(idat)
    out = bytearray(w * h * 4)
    prev = bytearray(stride)
    o = 0
    for y in range(h):
        filt = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        recon = bytearray(stride)
        for x in range(stride):
            left = recon[x - bpp] if x >= bpp else 0
            above = prev[x]
            above_left = prev[x - bpp] if x >= bpp else 0
            val = row[x]
            if filt == 0:
                recon[x] = val
            elif filt == 1:
                recon[x] = (val + left) & 0xFF
            elif filt == 2:
                recon[x] = (val + above) & 0xFF
            elif filt == 3:
                recon[x] = (val + ((left + above) // 2)) & 0xFF
            elif filt == 4:
                p = left + above - above_left
                pa = abs(p - left)
                pb = abs(p - above)
                pc = abs(p - above_left)
                pred = left if (pa <= pb and pa <= pc) else (
                    above if pb <= pc else above_left)
                recon[x] = (val + pred) & 0xFF
            else:
                raise ValueError("unknown PNG filter %d" % filt)
        for x in range(w):
            if color_type == 2:
                out[o] = recon[x * 3]
                out[o + 1] = recon[x * 3 + 1]
                out[o + 2] = recon[x * 3 + 2]
                out[o + 3] = 255
            else:
                out[o] = recon[x * 4]
                out[o + 1] = recon[x * 4 + 1]
                out[o + 2] = recon[x * 4 + 2]
                out[o + 3] = recon[x * 4 + 3]
            o += 4
        prev = recon
    return w, h, out


def build_palette_and_indices(rgba):
    seen = set()
    colors = []
    for i in range(0, len(rgba), 4):
        c = (rgba[i], rgba[i + 1], rgba[i + 2])
        if rgba[i + 3] < 128:
            c = MAGENTA
        if c not in seen:
            seen.add(c)
            colors.append(c)
    if MAGENTA in colors:
        colors.remove(MAGENTA)
    palette_rgb = [MAGENTA] + colors
    if len(palette_rgb) > 256:
        raise SystemExit("too many colours: %d non-transparent (max 255)"
                         % (len(palette_rgb) - 1))
    colour_to_idx = {c: i for i, c in enumerate(palette_rgb)}
    indices = []
    for i in range(0, len(rgba), 4):
        c = (rgba[i], rgba[i + 1], rgba[i + 2])
        if rgba[i + 3] < 128:
            c = MAGENTA
        indices.append(colour_to_idx[c])
    palette565 = [rgb565(c[0], c[1], c[2]) for c in palette_rgb]
    return palette565, indices


def pack(input_path, output_path, tile=16):
    if os.path.isdir(input_path):
        pngs = sorted(glob.glob(os.path.join(input_path, "*.png")))
        if not pngs:
            raise SystemExit("no PNG files found in %s" % input_path)
        input_path = pngs[0]
        if len(pngs) > 1:
            print("note: packing only %s (first of %d)" % (input_path, len(pngs)),
                  file=sys.stderr)

    w, h, rgba = read_png(input_path)
    if w % tile != 0 or h % tile != 0:
        raise SystemExit("image %dx%d is not a multiple of the tile size %d"
                         % (w, h, tile))

    palette565, indices = build_palette_and_indices(rgba)
    tile_count = (w // tile) * (h // tile)
    tiles = bytearray()
    for ty in range(0, h, tile):
        for tx in range(0, w, tile):
            for y in range(tile):
                for x in range(tile):
                    idx = (ty + y) * w + (tx + x)
                    tiles.append(indices[idx])

    with open(output_path, "wb") as f:
        f.write(b"PPAK")
        f.write(struct.pack("<HHHIH", 1, tile, tile, tile_count, len(palette565)))
        for c in palette565:
            f.write(struct.pack("<H", c))
        f.write(tiles)

    print("packed %s: %dx%d, %d tiles, %d colours -> %s"
          % (input_path, w, h, tile_count, len(palette565), output_path))


def gen_test(path, tile=16):
    """Generate a small test sheet with magenta transparency and a few colours."""
    w, h = tile * 4, tile * 2
    rgba = [0] * (w * h * 4)
    def put(x, y, colour, alpha=255):
        i = (y * w + x) * 4
        rgba[i] = colour[0]
        rgba[i + 1] = colour[1]
        rgba[i + 2] = colour[2]
        rgba[i + 3] = alpha

    # Fill with magenta (transparent) first.
    for i in range(0, len(rgba), 4):
        rgba[i] = 255
        rgba[i + 1] = 0
        rgba[i + 2] = 255
        rgba[i + 3] = 255

    colours = [(200, 120, 80), (120, 160, 100), (100, 130, 180),
               (230, 200, 120)]
    for t in range(8):
        tx = (t % 4) * tile
        ty = (t // 4) * tile
        col = colours[t % len(colours)]
        for y in range(2, tile - 2):
            for x in range(2, tile - 2):
                put(tx + x, ty + y, col)
        # a darker outline
        for x in range(tile):
            put(tx + x, ty, (60, 40, 30))
            put(tx + x, ty + tile - 1, (60, 40, 30))
        for y in range(tile):
            put(tx, ty + y, (60, 40, 30))
            put(tx + tile - 1, ty + y, (60, 40, 30))

    write_png(path, w, h, rgba)
    print("generated test sheet %s (%dx%d)" % (path, w, h))


def check(path):
    data = open(path, "rb").read()
    if data[:4] != b"PPAK":
        raise SystemExit("bad magic: %r" % data[:4])
    version, tile_w, tile_h, tile_count, palette_count = \
        struct.unpack_from("<HHHIH", data, 4)
    off = 4 + 2 + 2 + 2 + 4 + 2
    palette = list(struct.unpack_from("<%dH" % palette_count, data, off))
    off += palette_count * 2
    tile_bytes = tile_w * tile_h * tile_count
    if len(data) - off != tile_bytes:
        raise SystemExit("truncated: expected %d tile bytes, got %d"
                         % (tile_bytes, len(data) - off))
    print("PPAK v%d: %dx%d tiles, %d tiles, %d colours, %d bytes"
          % (version, tile_w, tile_h, tile_count, palette_count, len(data)))


def main():
    parser = argparse.ArgumentParser(description="Pack a PNG sheet into .pak")
    parser.add_argument("input", nargs="?")
    parser.add_argument("output", nargs="?")
    parser.add_argument("--tile", type=int, default=16)
    parser.add_argument("--gen-test", metavar="PNG")
    parser.add_argument("--check", metavar="PAK")
    args = parser.parse_args()

    if args.check:
        check(args.check)
        return
    if args.gen_test:
        gen_test(args.gen_test, args.tile)
        return
    if not args.input or not args.output:
        parser.error("input and output are required (or use --gen-test/--check)")
    pack(args.input, args.output, args.tile)


if __name__ == "__main__":
    main()
