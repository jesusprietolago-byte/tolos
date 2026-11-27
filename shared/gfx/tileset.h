#pragma once

#include <vector>

#include "core/types.h"

namespace pp {

// A flat collection of square RGB565 tiles. Tiles are generated procedurally
// for now; the asset pipeline will replace this with indexed tilesets loaded
// from the .pak file.
class Tileset {
public:
    explicit Tileset(int tileSize);

    int tileSize() const { return size_; }
    int count() const { return static_cast<int>(px_.size() / (size_ * size_)); }

    void addTile(const uint16_t* pixels);
    const uint16_t* tile(int id) const;

private:
    int size_ = 16;
    std::vector<uint16_t> px_;
};

}  // namespace pp
