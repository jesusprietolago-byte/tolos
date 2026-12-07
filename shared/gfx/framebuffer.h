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
    Rect dirty() const { return dirty_; }
    void clearDirty() { dirty_ = {}; }

private:
    Rect clip(const Rect& r) const;

    int w_ = 0;
    int h_ = 0;
    uint16_t* px_ = nullptr;
    Rect dirty_;
};

}  // namespace pp
