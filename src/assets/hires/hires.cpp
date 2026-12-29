#include "assets/hires/hires.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb/stb_image.h"

#include <fstream>

namespace goc::assets::hires {
namespace {
std::string g_root;
}

void configure(const std::string& pack_root) { g_root = pack_root; }

void configure_from_env() {
#ifdef _WIN32
    char buf[1024];
    std::size_t len = 0;
    if (getenv_s(&len, buf, sizeof(buf), "OG_HIRES_DIR") == 0 && len > 1) configure(buf);
#else
    if (const char* v = std::getenv("OG_HIRES_DIR")) configure(v);
#endif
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

std::size_t attach(TileBank& bank, const std::string& bank_rel) {
    if (g_root.empty()) return 0;
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(g_root) / fs::path(bank_rel);
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return 0;
    std::size_t n = 0;
    auto& tiles = bank.mutable_tiles();
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        Tile& t = tiles[i];
        char name[32];
        std::snprintf(name, sizeof(name), "tile_%04zu.png", i);
        int w = 0, h = 0;
        std::vector<Rgba> px;
        if (!load_png((dir / name).string(), w, h, px)) continue;
        if (w != t.w * kScale || h != t.h * kScale) continue;
        t.hi = std::move(px);
        t.hi_scale = kScale;
        ++n;
    }
    std::fprintf(stderr, "[hires] %s: %zu of %zu tiles\n", bank_rel.c_str(), n, tiles.size());
    return n;
}

}  // namespace goc::assets::hires
