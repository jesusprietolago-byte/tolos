#pragma once

#include <cstddef>

#include "core/types.h"
#include "platform/platform.h"

namespace pp {

// RGB565 framebuffer with dirty-rectangle tracking.
//
// On the device this buffer lives in PSRAM; on the visualizer it is a plain
// heap vector. Only the dirty region is ever pushed to the display, which is
// what makes 30 FPS possible over SPI.
class Framebuffer {
public:
    Framebuffer(int width, int height);
    ~Framebuffer();

    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    int width() const { return w_; }
    int height() const { return h_; }
    uint16_t* pixels() { return px_; }
    const uint16_t* pixels() const { return px_; }

    void clear(uint16_t colour);
    void setPixel(int x, int y, uint16_t colour);
    void fillRect(const Rect& r, uint16_t colour);
    void fillCircle(int cx, int cy, int radius, uint16_t colour);
    void fillEllipse(int cx, int cy, int rx, int ry, uint16_t colour);

    // Copies src into the framebuffer, skipping pixels equal to key.
    void blit(const uint16_t* src, int sw, int sh, int dx, int dy, uint16_t key);
    void blitFlipX(const uint16_t* src, int sw, int sh, int dx, int dy, uint16_t key);
    void copyFrom(const Framebuffer& src, const Rect& r);

    void markDirty(const Rect& r);

    // Dirty tracking keeps a small, fixed set of disjoint regions per frame so
    // that two unrelated updates (for example the mascot and the HUD) do not
    // get wrapped into one screen-wide envelope. Four slots cover the elements
    // the world draws (mascot, HUD, toast, debug overlay); any extra region is
    // folded into the slot that grows the least, so the set never allocates and
    // never exceeds kMaxDirtyRects.
    static constexpr int kMaxDirtyRects = 4;

    int dirtyCount() const { return dirtyCount_; }
    // Out-of-range indices return an empty rect instead of reading past the
    // set; consumers can loop on dirtyCount() only.
    Rect dirtyRect(int index) const {
        return (index >= 0 && index < dirtyCount_) ? dirtyRects_[index] : Rect{};
    }

    // Compatibility view: the bounding box of every dirty region. Existing
    // consumers (debug overlay, firmware logging) keep working unchanged.
    Rect dirty() const { return dirtyBounds_; }
    void clearDirty();

private:
    Rect clip(const Rect& r) const;
    void addDirty(const Rect& r);
    void removeDirty(int index);
    void normalizeDirty();

    int w_ = 0;
    int h_ = 0;
    uint16_t* px_ = nullptr;
    Rect dirtyRects_[kMaxDirtyRects]{};
    int dirtyCount_ = 0;
    Rect dirtyBounds_{};
};

}  // namespace pp
