#include "gfx/sprite.h"

namespace pp {

Sprite::Sprite(int width, int height)
    : w_(width), h_(height), px_(static_cast<size_t>(width) * height, kTransparent) {}

void Sprite::clear(uint16_t colour) {
    for (auto& p : px_) p = colour;
}

void Sprite::setPixel(int x, int y, uint16_t colour) {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return;
    px_[static_cast<size_t>(y) * w_ + x] = colour;
}

void Sprite::fillRect(int x, int y, int w, int h, uint16_t colour) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > w_ ? w_ : x + w;
    int y1 = y + h > h_ ? h_ : y + h;
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx)
            px_[static_cast<size_t>(yy) * w_ + xx] = colour;
}

void Sprite::circle(int cx, int cy, int radius, uint16_t colour) {
    const int r2 = radius * radius;
    for (int y = cy - radius; y <= cy + radius; ++y) {
        for (int x = cx - radius; x <= cx + radius; ++x) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r2) setPixel(x, y, colour);
        }
    }
}

void Sprite::draw(Framebuffer& fb, int x, int y) const {
    fb.blit(px_.data(), w_, h_, x, y, kTransparent);
}

}  // namespace pp
