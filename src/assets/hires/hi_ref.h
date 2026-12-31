// Lazy link from a tile / sprite to its 2x twin PNG (assets/hires). Only a
// shared folder name and an index are stored per tile; the PNG is read the
// first time the art is drawn enlarged, so a big pack costs nothing up front.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace goc::assets {

struct HiRef {
    std::shared_ptr<const std::string> dir;   // <pack>/<bank>/ holding the PNGs
    std::shared_ptr<const std::string> alt;   // tried first (menu-palette variant)
    std::int32_t idx = -1;                    // file number
    bool tile_name = false;                   // tile_NNNN.png instead of frame_NNNN.png
    std::int8_t state = 0;                    // 0 not tried, 1 loaded, 2 unavailable
};

}  // namespace goc::assets
