#include "gfx/framebuffer.h"

#include <algorithm>
#include <cstring>

namespace pp {
namespace {

long dirtyArea(const Rect& r) { return static_cast<long>(r.w) * static_cast<long>(r.h); }

bool dirtyContains(const Rect& outer, const Rect& inner) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.right() <= outer.right() &&
           inner.bottom() <= outer.bottom();
}

bool dirtyOverlaps(const Rect& a, const Rect& b) { return !a.intersect(b).empty(); }

// True when the two rects touch along a full/partial edge. They must already be
// disjoint: an overlap is always merged.
bool dirtySharesEdge(const Rect& a, const Rect& b) {
    const bool verticalOverlap =
        std::min(a.bottom(), b.bottom()) > std::max(a.y, b.y);
    const bool horizontalOverlap =
        std::min(a.right(), b.right()) > std::max(a.x, b.x);
    return ((a.right() == b.x || b.right() == a.x) && verticalOverlap) ||
           ((a.bottom() == b.y || b.bottom() == a.y) && horizontalOverlap);
}

// Merging two separate regions is only worth it when the envelope does not add
// much extra area. Overlapping rects always merge (the union is never larger
// than their sum); touching rects merge while the waste stays below 25%.
bool dirtyShouldMerge(const Rect& a, const Rect& b) {
    if (dirtyContains(a, b) || dirtyContains(b, a)) return true;
    if (dirtyOverlaps(a, b)) return true;
    if (!dirtySharesEdge(a, b)) return false;
    Rect u = a;
    u.include(b);
    const long sum = dirtyArea(a) + dirtyArea(b);
    return dirtyArea(u) <= sum + sum / 4;
}

}  // namespace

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
    dirtyCount_ = 1;
    dirtyRects_[0] = {0, 0, w_, h_};
    dirtyBounds_ = dirtyRects_[0];
}

void Framebuffer::clearDirty() {
    dirtyCount_ = 0;
    dirtyBounds_ = {};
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
    if (!a.empty()) addDirty(a);
}

void Framebuffer::addDirty(const Rect& r) {
    Rect a = r;

    // Absorb anything contained, overlapping or cheap to merge. Restart after
    // every change because growing `a` can make it touch another region.
    for (int i = 0; i < dirtyCount_;) {
        if (dirtyContains(dirtyRects_[i], a)) return;  // already covered
        if (dirtyContains(a, dirtyRects_[i])) {
            removeDirty(i);
            continue;
        }
        if (dirtyShouldMerge(dirtyRects_[i], a)) {
            a.include(dirtyRects_[i]);
            removeDirty(i);
            i = 0;
            continue;
        }
        ++i;
    }

    if (dirtyCount_ < kMaxDirtyRects) {
        dirtyRects_[dirtyCount_++] = a;
    } else {
        // The set is full: fold the new area into the slot that adds the least
        // pixels. This keeps the set bounded without dynamic allocation and
        // keeps the damage as small as the fixed capacity allows.
        int best = 0;
        long bestGrowth = -1;
        for (int i = 0; i < dirtyCount_; ++i) {
            Rect u = dirtyRects_[i];
            u.include(a);
            const long growth = dirtyArea(u) - dirtyArea(dirtyRects_[i]);
            if (bestGrowth < 0 || growth < bestGrowth) {
                bestGrowth = growth;
                best = i;
            }
        }
        dirtyRects_[best].include(a);
    }

    normalizeDirty();
}

void Framebuffer::removeDirty(int index) {
    for (int i = index; i + 1 < dirtyCount_; ++i) dirtyRects_[i] = dirtyRects_[i + 1];
    --dirtyCount_;
}

void Framebuffer::normalizeDirty() {
    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < dirtyCount_ && !changed; ++i) {
            for (int j = i + 1; j < dirtyCount_; ++j) {
                if (dirtyContains(dirtyRects_[i], dirtyRects_[j])) {
                    removeDirty(j);
                    changed = true;
                    break;
                }
                if (dirtyContains(dirtyRects_[j], dirtyRects_[i])) {
                    removeDirty(i);
                    changed = true;
                    break;
                }
                if (dirtyShouldMerge(dirtyRects_[i], dirtyRects_[j])) {
                    dirtyRects_[i].include(dirtyRects_[j]);
                    removeDirty(j);
                    changed = true;
                    break;
                }
            }
        }
    }

    dirtyBounds_ = {};
    for (int i = 0; i < dirtyCount_; ++i) dirtyBounds_.include(dirtyRects_[i]);
}

}  // namespace pp
