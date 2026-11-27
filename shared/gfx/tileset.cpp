#include "gfx/tileset.h"

namespace pp {

Tileset::Tileset(int tileSize) : size_(tileSize) {}

void Tileset::addTile(const uint16_t* pixels) {
    if (!pixels) return;
    px_.insert(px_.end(), pixels, pixels + size_ * size_);
}

const uint16_t* Tileset::tile(int id) const {
    if (id < 0 || id >= count()) return nullptr;
    return px_.data() + static_cast<size_t>(id) * size_ * size_;
}

}  // namespace pp
