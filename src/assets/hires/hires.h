// Optional 2x art pack. If a pack folder is configured, banks link each tile /
// sprite to a hi-res PNG twin; the PNG is read on first enlarged draw. Anything
// missing keeps the original art, so a partial or absent pack is always safe.
//
// Pack layout (mirrors the game folder; PNGs are RGBA, alpha 0 = transparent):
//   <pack>/Graphics/Map Graphics/locations.tyl/tile_0000.png   (2x the tile size)
//   <pack>/Graphics/Menu/Menu Buttons.spr@menu-bmp-palette/frame_0000.png
//   <pack>/Graphics/PeopleSprites.dat/frame_00000.png          (descriptor index)
//   <pack>/Graphics/Menu/Main Menu.png                         (page BMPs)
// The original game files and the pack are never modified or shipped by this repo.
#pragma once

#include <string>
#include <vector>

#include "assets/bmp/bmp.h"
#include "assets/damage/damage_dat.h"
#include "assets/furniture/furniture.h"
#include "assets/hires/hi_ref.h"
#include "assets/people/people.h"
#include "assets/spr/spr.h"
#include "assets/tyl/tyl.h"

namespace goc::assets::hires {

constexpr int kScale = 2;

// Point the loader at a pack folder; empty turns the feature off.
void configure(const std::string& pack_root);
// configure() from the OG_HIRES_DIR environment variable (no-op if unset).
void configure_from_env();
bool enabled();
// Git commit this binary was configured from ("unknown" outside a git checkout).
const char* build_commit();

// Decode one PNG to RGBA; false on any failure (missing file, bad PNG).
bool load_png(const std::string& path, int& w, int& h, std::vector<Rgba>& out);

// Link tiles / frames to <pack>/<bank_rel>/tile_NNNN.png (frame_NNNN.png).
// Returns how many were linked (0 when the pack has no such folder).
std::size_t attach(TileBank& bank, const std::string& bank_rel);
// `bank_rel_alt` (e.g. the "@menu-bmp-palette" folder) is tried first.
std::size_t attach(SpriteBank& bank, const std::string& bank_rel,
                   const std::string& bank_rel_alt = {});
std::size_t attach(PeopleBank& bank, const std::string& bank_rel);
std::size_t attach(FurnitureBank& bank, const std::string& bank_rel);
std::size_t attach(DamageBank& bank, const std::string& bank_rel);
// SpriteBank::load's hook: derive the bank folder from a file path that has a
// "Graphics" component, then attach(). No-op when off.
void attach_auto(SpriteBank& bank, const std::string& file_path);
// Banks decoded against a menu page BMP's palette: use the pack's "<name>.spr@menu-bmp-palette" folder.
void attach_menu_variant(SpriteBank& bank, const std::string& file_path);
void attach_auto(Bmp8& bmp, const std::string& file_path);   // load_bmp8's hook

// A full-page BMP: <pack>/<rel without .bmp>.png (eager, one file).
bool attach(Bmp8& bmp, const std::string& bmp_rel);

// Read the twin now if linked and not yet read. True when `hi` is usable.
bool ensure_slow(const Tile& t);
bool ensure_slow(const Sprite& s);
inline bool ensure(const Tile& t) {
    if (t.hi_scale > 0) return true;
    return t.hi_ref.dir && t.hi_ref.state == 0 && ensure_slow(t);
}
inline bool ensure(const Sprite& s) {
    if (s.hi_scale > 0) return true;
    return s.hi_ref.dir && s.hi_ref.state == 0 && ensure_slow(s);
}

}  // namespace goc::assets::hires
