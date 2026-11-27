#include "gfx/tilemap.h"

#include <algorithm>

namespace pp {

Tilemap::Tilemap(int width, int height, int tileSize)
    : w_(width), h_(height), tile_(tileSize),
      tiles_(static_cast<size_t>(width) * height, 0) {}

void Tilemap::draw(Framebuffer& fb, const Tileset& tiles, const Rect& area) const {
    const int t = tiles.tileSize();
    const int x0 = std::max(0, area.x / t);
    const int y0 = std::max(0, area.y / t);
    const int x1 = std::min(w_, (area.right() + t - 1) / t);
    const int y1 = std::min(h_, (area.bottom() + t - 1) / t);

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const uint16_t* px = tiles.tile(at(x, y));
            if (px) fb.blit(px, t, t, x * t, y * t, kTransparent);
        }
    }
}

}  // namespace pp
