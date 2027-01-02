#include "assets/hires/hires.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb/stb_image.h"

namespace goc::assets::hires {
namespace {
namespace fs = std::filesystem;
std::string g_root;

using DirPtr = std::shared_ptr<const std::string>;

// <pack>/<rel> as a shared dir string, or null if that folder doesn't exist.
DirPtr bank_dir(const std::string& rel) {
    if (g_root.empty() || rel.empty()) return nullptr;
    const fs::path d = fs::path(g_root) / fs::path(rel);
    std::error_code ec;
    if (!fs::is_directory(d, ec)) return nullptr;
    return std::make_shared<const std::string>(d.string());
}

std::string png_name(std::int32_t idx, bool tile_name) {
    char name[40];
    std::snprintf(name, sizeof(name), tile_name ? "tile_%04d.png" : "frame_%04d.png", idx);
    return name;
}

void link(HiRef& r, const DirPtr& dir, const DirPtr& alt, std::size_t idx, bool tile_name) {
    r.dir = dir;
    r.alt = alt;
    r.idx = static_cast<std::int32_t>(idx);
    r.tile_name = tile_name;
    r.state = 0;
}

template <class T>
bool ensure_impl(const T& t) {
    HiRef& r = t.hi_ref;
    r.state = 2;   // unavailable until proven otherwise
    const std::string name = png_name(r.idx, r.tile_name);
    int w = 0, h = 0;
    std::vector<Rgba> px;
    const bool ok =
        (r.alt && load_png((fs::path(*r.alt) / name).string(), w, h, px)) ||
        (r.dir && load_png((fs::path(*r.dir) / name).string(), w, h, px));
    if (!ok || w != t.w * kScale || h != t.h * kScale) {
        // Say why, once per item and at most 40 times, so a grainy patch on
        // screen can be traced to a missing or wrong-sized PNG.
        static int logged = 0;
        if (logged < 40) {
            ++logged;
            const std::string& d = r.dir ? *r.dir : (r.alt ? *r.alt : std::string());
            if (!ok)
                std::fprintf(stderr, "[hires] no PNG: %s/%s\n", d.c_str(), name.c_str());
            else
                std::fprintf(stderr, "[hires] wrong size: %s/%s is %dx%d, want %dx%d\n", d.c_str(),
                             name.c_str(), w, h, t.w * kScale, t.h * kScale);
        }
        return false;
    }
    t.hi = std::move(px);
    t.hi_scale = kScale;
    r.state = 1;
    return true;
}

template <class Range, class Get>
std::size_t attach_range(Range& items, const std::string& bank_rel, const std::string& alt_rel,
                         bool tile_name, const char* what, Get get) {
    const DirPtr dir = bank_dir(bank_rel);
    const DirPtr alt = alt_rel.empty() ? nullptr : bank_dir(alt_rel);
    if (!dir && !alt) return 0;
    std::size_t n = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        auto& t = get(items[i]);
        if (t.w <= 0 || t.h <= 0) continue;
        link(t.hi_ref, dir, alt, i, tile_name);
        ++n;
    }
    std::fprintf(stderr, "[hires] %s: %zu %s linked\n", bank_rel.c_str(), n, what);
    return n;
}
}  // namespace

void configure(const std::string& pack_root) { g_root = pack_root; }

#ifndef GOC_BUILD_COMMIT
#define GOC_BUILD_COMMIT "unknown"
#endif
const char* build_commit() { return GOC_BUILD_COMMIT; }

void configure_from_env() {
#ifdef _WIN32
    char buf[1024];
    std::size_t len = 0;
    if (getenv_s(&len, buf, sizeof(buf), "OG_HIRES_DIR") == 0 && len > 1) configure(buf);
#else
    if (const char* v = std::getenv("OG_HIRES_DIR")) configure(v);
#endif
    std::fprintf(stderr, "[hires] build %s, 2x pack: %s\n", build_commit(),
                 g_root.empty() ? "off" : g_root.c_str());
}

bool enabled() { return !g_root.empty(); }

bool load_png(const std::string& path, int& w, int& h, std::vector<Rgba>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    const std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),
                                          std::istreambuf_iterator<char>());
    if (data.empty() || data.size() > (64u << 20)) return false;
    int comp = 0;
    unsigned char* px = stbi_load_from_memory(data.data(), static_cast<int>(data.size()),
                                              &w, &h, &comp, 4);
    if (!px) return false;
    out.resize(static_cast<std::size_t>(w) * h);
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = Rgba{px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]};
    stbi_image_free(px);
    return true;
}

bool ensure_slow(const Tile& t) { return ensure_impl(t); }
bool ensure_slow(const Sprite& s) { return ensure_impl(s); }

std::size_t attach(TileBank& bank, const std::string& bank_rel) {
    return attach_range(bank.mutable_tiles(), bank_rel, {}, true, "tiles",
                        [](Tile& t) -> Tile& { return t; });
}

std::size_t attach(SpriteBank& bank, const std::string& bank_rel, const std::string& bank_rel_alt) {
    return attach_range(bank.mutable_frames(), bank_rel, bank_rel_alt, false, "frames",
                        [](Sprite& s) -> Sprite& { return s; });
}

std::size_t attach(PeopleBank& bank, const std::string& bank_rel) {
    // Tile carries w/h; the descriptor index is the file number.
    const DirPtr dir = bank_dir(bank_rel);
    if (!dir) return 0;
    std::size_t n = 0;
    for (std::size_t i = 0; i < bank.sprite_count(); ++i) {
        Tile& t = bank.mutable_sprite(i).tile;
        if (t.w <= 0 || t.h <= 0) continue;
        link(t.hi_ref, dir, nullptr, i, false);
        ++n;
    }
    std::fprintf(stderr, "[hires] %s: %zu sprites linked\n", bank_rel.c_str(), n);
    return n;
}

std::size_t attach(FurnitureBank& bank, const std::string& bank_rel) {
    const DirPtr dir = bank_dir(bank_rel);
    if (!dir) return 0;
    std::size_t n = 0;
    for (std::size_t i = 0; i < bank.sprite_count(); ++i) {
        Tile& t = bank.mutable_sprite(i).tile;
        if (t.w <= 0 || t.h <= 0) continue;
        link(t.hi_ref, dir, nullptr, i, false);
        ++n;
    }
    std::fprintf(stderr, "[hires] %s: %zu sprites linked\n", bank_rel.c_str(), n);
    return n;
}

std::size_t attach(DamageBank& bank, const std::string& bank_rel) {
    auto* frames = bank.mutable_frames();
    const DirPtr dir = bank_dir(bank_rel);
    if (!frames || !dir) return 0;
    std::size_t n = 0;
    for (std::size_t i = 0; i < frames->size(); ++i) {
        Tile& t = (*frames)[i].tile;
        if (t.w <= 0 || t.h <= 0) continue;
        link(t.hi_ref, dir, nullptr, i, false);
        ++n;
    }
    std::fprintf(stderr, "[hires] %s: %zu frames linked\n", bank_rel.c_str(), n);
    return n;
}

namespace {
// "<...>/Graphics/x/y.spr" -> "Graphics/x/y.spr" (also Tutorials/...); empty when neither root is in the path.
std::string graphics_rel(const std::string& file_path) {
    const fs::path p(file_path);
    std::vector<std::string> parts;
    for (const auto& c : p) parts.push_back(c.string());
    for (std::size_t i = 0; i < parts.size(); ++i) {
        std::string low = parts[i];
        std::transform(low.begin(), low.end(), low.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (low != "graphics" && low != "tutorials") continue;   // the game folder's art roots
        fs::path rel;
        for (std::size_t j = i; j < parts.size(); ++j) rel /= parts[j];
        return rel.generic_string();
    }
    return {};
}
}  // namespace

void attach_auto(SpriteBank& bank, const std::string& file_path) {
    if (g_root.empty()) return;
    const std::string rel = graphics_rel(file_path);
    if (!rel.empty()) attach(bank, rel);
}

void attach_menu_variant(SpriteBank& bank, const std::string& file_path) {
    if (g_root.empty()) return;
    const std::string rel = graphics_rel(file_path);
    if (!rel.empty()) attach(bank, rel + "@menu-bmp-palette", rel + "@menu-bmp-palette");
}

void attach_auto(Bmp8& bmp, const std::string& file_path) {
    if (g_root.empty() || bmp.image.hi_scale > 0) return;
    const std::string rel = graphics_rel(file_path);
    if (!rel.empty()) attach(bmp, rel);
}

bool attach(Bmp8& bmp, const std::string& bmp_rel) {
    if (g_root.empty()) return false;
    std::string rel = bmp_rel;
    if (rel.size() > 4) rel.replace(rel.size() - 4, 4, ".png");
    int w = 0, h = 0;
    std::vector<Rgba> px;
    if (!load_png((fs::path(g_root) / rel).string(), w, h, px)) return false;
    if (w != bmp.image.w * kScale || h != bmp.image.h * kScale) return false;
    bmp.image.hi = std::move(px);
    bmp.image.hi_scale = kScale;
    return true;
}

}  // namespace goc::assets::hires
