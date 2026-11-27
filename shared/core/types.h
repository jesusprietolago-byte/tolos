#pragma once

#include <algorithm>
#include <cstdint>

namespace pp {

struct Point {
    int x = 0;
    int y = 0;
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;

    bool empty() const { return w <= 0 || h <= 0; }
    int right() const { return x + w; }
    int bottom() const { return y + h; }

    bool contains(int px, int py) const {
        return px >= x && px < right() && py >= y && py < bottom();
    }

    void include(const Rect& o) {
        if (o.empty()) return;
        if (empty()) { *this = o; return; }
        int nx = std::min(x, o.x);
        int ny = std::min(y, o.y);
        int nr = std::max(right(), o.right());
        int nb = std::max(bottom(), o.bottom());
        x = nx; y = ny; w = nr - nx; h = nb - ny;
    }

    Rect intersect(const Rect& o) const {
        int nx = std::max(x, o.x);
        int ny = std::max(y, o.y);
        int nr = std::min(right(), o.right());
        int nb = std::min(bottom(), o.bottom());
        if (nr <= nx || nb <= ny) return {};
        return {nx, ny, nr - nx, nb - ny};
    }
};

// RGB565 helpers. The whole renderer works in this format so the same
// framebuffer can be pushed to the ST7796 over SPI without conversion.
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Colour key used for sprite transparency. Magenta is not in the game palette.
constexpr uint16_t kTransparent = 0xF81F;

}  // namespace pp
