#pragma once

#include <cstdint>

#include "gfx/framebuffer.h"

namespace pp {

// Minimal 5x7 bitmap font. Lowercase is folded to uppercase; unknown glyphs
// render as a filled box so missing characters are obvious on screen.
class Font {
public:
    static int charWidth() { return 5; }
    static int charHeight() { return 7; }
    static int lineHeight() { return 9; }
    static int textWidth(const char* text, int scale = 1);
    static int draw(Framebuffer& fb, int x, int y, const char* text, uint16_t colour,
                    int scale = 1);
};

}  // namespace pp
