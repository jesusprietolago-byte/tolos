#include "gfx/framebuffer.h"

#include <cstring>

namespace pp {

Framebuffer::Framebuffer(int width, int height)
    : w_(width), h_(height) {
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    px_ = static_cast<uint16_t*>(allocLarge(count * sizeof(uint16_t)));
    if (px_) std::memset(px_, 0, count * sizeof(uint16_t));
}

Framebuffer::~Framebuffer() {
    freeLarge(px_);
    px_ = nullptr;
}

Rect Framebuffer::clip(const Rect& r) const {
    return r.intersect({0, 0, w_, h_});
}

void Framebuffer::clear(uint16_t colour) {
    const std::size_t count = static_cast<std::size_t>(w_) * h_;
    for (std::size_t i = 0; i < count; ++i) px_[i] = colour;
    dirty_ = {0, 0, w_, h_};
}

void Framebuffer::setPixel(int x, int y, uint16_t colour) {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return;
    px_[static_cast<size_t>(y) * w_ + x] = colour;
    markDirty({x, y, 1, 1});
}

void Framebuffer::fillRect(const Rect& r, uint16_t colour) {
    Rect a = clip(r);
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        uint16_t* row = px_ + static_cast<size_t>(y) * w_ + a.x;
        for (int x = 0; x < a.w; ++x) row[x] = colour;
    }
    markDirty(a);
}

void Framebuffer::fillCircle(int cx, int cy, int radius, uint16_t colour) {
    if (radius <= 0) return;
    const int r2 = radius * radius;
    Rect a = clip({cx - radius, cy - radius, radius * 2 + 1, radius * 2 + 1});
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        const int dy = y - cy;
        uint16_t* row = px_ + static_cast<size_t>(y) * w_;
        for (int x = a.x; x < a.right(); ++x) {
            const int dx = x - cx;
            if (dx * dx + dy * dy <= r2) row[x] = colour;
        }
    }
    markDirty(a);
}

void Framebuffer::fillEllipse(int cx, int cy, int rx, int ry, uint16_t colour) {
    if (rx <= 0 || ry <= 0) return;
    Rect a = clip({cx - rx, cy - ry, rx * 2 + 1, ry * 2 + 1});
    if (a.empty()) return;
    const float irx = 1.0f / (rx * rx);
    const float iry = 1.0f / (ry * ry);
    for (int y = a.y; y < a.bottom(); ++y) {
        const int dy = y - cy;
        uint16_t* row = px_ + static_cast<size_t>(y) * w_;
        for (int x = a.x; x < a.right(); ++x) {
            const int dx = x - cx;
            if (static_cast<float>(dx * dx) * irx + static_cast<float>(dy * dy) * iry <= 1.0f)
                row[x] = colour;
        }
    }
    markDirty(a);
}

void Framebuffer::blit(const uint16_t* src, int sw, int sh, int dx, int dy,
                       uint16_t key) {
    if (!src || sw <= 0 || sh <= 0) return;
    Rect a = clip({dx, dy, sw, sh});
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        const uint16_t* s = src + static_cast<size_t>(y - dy) * sw + (a.x - dx);
        uint16_t* d = px_ + static_cast<size_t>(y) * w_ + a.x;
        for (int x = 0; x < a.w; ++x) {
            uint16_t c = s[x];
            if (c != key) d[x] = c;
        }
    }
    markDirty(a);
}

void Framebuffer::blitFlipX(const uint16_t* src, int sw, int sh, int dx, int dy,
                            uint16_t key) {
    if (!src || sw <= 0 || sh <= 0) return;
    Rect a = clip({dx, dy, sw, sh});
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        const uint16_t* s = src + static_cast<size_t>(y - dy) * sw;
        uint16_t* d = px_ + static_cast<size_t>(y) * w_ + a.x;
        for (int x = 0; x < a.w; ++x) {
            uint16_t c = s[sw - 1 - (a.x - dx + x)];
            if (c != key) d[x] = c;
        }
    }
    markDirty(a);
}

void Framebuffer::copyFrom(const Framebuffer& src, const Rect& r) {
    Rect a = clip(r).intersect({0, 0, src.w_, src.h_});
    if (a.empty()) return;
    for (int y = a.y; y < a.bottom(); ++y) {
        const uint16_t* s = src.px_ + static_cast<size_t>(y) * src.w_ + a.x;
        uint16_t* d = px_ + static_cast<size_t>(y) * w_ + a.x;
        for (int x = 0; x < a.w; ++x) d[x] = s[x];
    }
    markDirty(a);
}

void Framebuffer::markDirty(const Rect& r) {
    Rect a = clip(r);
    if (!a.empty()) dirty_.include(a);
}

}  // namespace pp
