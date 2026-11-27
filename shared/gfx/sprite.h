#pragma once

#include <vector>

#include "gfx/framebuffer.h"

namespace pp {

// A small RGBA-free sprite: RGB565 with a magenta colour key.
class Sprite {
public:
    Sprite(int width, int height);

    int width() const { return w_; }
    int height() const { return h_; }
    const uint16_t* pixels() const { return px_.data(); }

    void clear(uint16_t colour);
    void setPixel(int x, int y, uint16_t colour);
    void fillRect(int x, int y, int w, int h, uint16_t colour);
    void circle(int cx, int cy, int radius, uint16_t colour);
    void draw(Framebuffer& fb, int x, int y) const;

private:
    int w_ = 0;
    int h_ = 0;
    std::vector<uint16_t> px_;
};

}  // namespace pp
