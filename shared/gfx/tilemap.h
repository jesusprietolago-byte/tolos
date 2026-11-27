#pragma once

#include <vector>

#include "gfx/framebuffer.h"
#include "gfx/tileset.h"

namespace pp {

// A grid of tile indices. Drawing is clipped to the requested area so a room
// can be restored under a moving sprite without touching the whole screen.
class Tilemap {
public:
    Tilemap(int width, int height, int tileSize);

    int width() const { return w_; }
    int height() const { return h_; }
    int tileSize() const { return tile_; }

    uint8_t& at(int x, int y) { return tiles_[static_cast<size_t>(y) * w_ + x]; }
    uint8_t at(int x, int y) const { return tiles_[static_cast<size_t>(y) * w_ + x]; }

    void draw(Framebuffer& fb, const Tileset& tiles, const Rect& area) const;

private:
    int w_ = 0;
    int h_ = 0;
    int tile_ = 16;
    std::vector<uint8_t> tiles_;
};

}  // namespace pp
