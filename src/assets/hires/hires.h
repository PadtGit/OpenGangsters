// Optional 2x art pack. If a pack folder is configured, tile banks pick up a
// hi-res twin for each tile that has a PNG in the pack; anything missing keeps
// the original art, so a partial or absent pack is always safe.
//
// Pack layout (mirrors the game folder; PNGs are RGBA, alpha 0 = transparent):
//   <pack>/Graphics/Map Graphics/locations.tyl/tile_0000.png   (2x the tile size)
// The tile index is the bank's tile index. The original game files and the
// pack are never modified or shipped by this repo.
#pragma once

#include <string>
#include <vector>

#include "assets/bmp/bmp.h"
#include "assets/spr/spr.h"
#include "assets/tyl/tyl.h"

namespace goc::assets::hires {

constexpr int kScale = 2;

// Point the loader at a pack folder; empty turns the feature off.
void configure(const std::string& pack_root);
// configure() from the OG_HIRES_DIR environment variable (no-op if unset).
void configure_from_env();
bool enabled();

// Decode one PNG to RGBA; false on any failure (missing file, bad PNG).
bool load_png(const std::string& path, int& w, int& h, std::vector<Rgba>& out);

// Attach hi-res twins to `tiles`, read from <pack>/<bank_rel>/tile_NNNN.png
// (bank_rel e.g. "Graphics/Map Graphics/locations.tyl"). A tile whose PNG is
// missing or not exactly kScale x its size is left as is. Returns the number
// of tiles that got a twin.
std::size_t attach(TileBank& bank, const std::string& bank_rel);

// The same for a sprite bank: <pack>/<bank_rel>/frame_NNNN.png. Menu banks
// that the game decodes with a page BMP's palette use the
// "<name>.spr@menu-bmp-palette" folder; if `bank_rel_alt` is non-empty it is
// tried first for each frame.
std::size_t attach(SpriteBank& bank, const std::string& bank_rel,
                   const std::string& bank_rel_alt = {});

// A full-page BMP: <pack>/<rel without .bmp>.png (e.g. Graphics/Menu/Main Menu.png).
bool attach(Bmp8& bmp, const std::string& bmp_rel);

}  // namespace goc::assets::hires
