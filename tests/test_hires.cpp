// 2x art pack: tiles pick up PNG twins from a pack folder, a missing or
// wrong-sized PNG keeps the original art, and blit_scaled draws the hi-res
// pixels when zoomed in and the original at zoom 1 / without a twin.
// Pure-layer: the pack is written to a temp folder, no game files needed.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#include "assets/hires/hires.h"
#include "assets/tyl/tyl.h"
#include "game/ui/chrome.h"
#include "game/ui/scaled_blit.h"
#include "present/views/iso_view.h"
#include "test_framework.h"

namespace {
using goc::assets::Rgba;
using goc::assets::Tile;
using goc::assets::TileBank;
namespace fs = std::filesystem;

std::uint32_t crc32(const std::uint8_t* d, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        c ^= d[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
void put32(std::vector<std::uint8_t>& v, std::uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<std::uint8_t>(x >> s));
}
void chunk(std::vector<std::uint8_t>& out, const char* type,
           const std::vector<std::uint8_t>& body) {
    put32(out, static_cast<std::uint32_t>(body.size()));
    std::vector<std::uint8_t> tb(type, type + 4);
    tb.insert(tb.end(), body.begin(), body.end());
    out.insert(out.end(), tb.begin(), tb.end());
    put32(out, crc32(tb.data(), tb.size()));
}
// RGBA PNG with one stored (uncompressed) deflate block.
void write_png(const fs::path& p, int w, int h, const std::vector<Rgba>& px) {
    std::vector<std::uint8_t> raw;
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            const Rgba& c = px[static_cast<std::size_t>(y) * w + x];
            raw.insert(raw.end(), {c.r, c.g, c.b, c.a});
        }
    }
    const std::uint16_t len = static_cast<std::uint16_t>(raw.size());
    std::vector<std::uint8_t> z = {0x78, 0x01, 0x01};
    z.push_back(len & 0xFF); z.push_back(len >> 8);
    z.push_back(static_cast<std::uint8_t>(~len & 0xFF)); z.push_back(static_cast<std::uint8_t>(~len >> 8));
    z.insert(z.end(), raw.begin(), raw.end());
    std::uint32_t a = 1, b = 0;
    for (auto v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    put32(z, (b << 16) | a);
    std::vector<std::uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<std::uint8_t> ihdr;
    put32(ihdr, static_cast<std::uint32_t>(w)); put32(ihdr, static_cast<std::uint32_t>(h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(png, "IHDR", ihdr);
    chunk(png, "IDAT", z);
    chunk(png, "IEND", {});
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(png.data()),
                                             static_cast<std::streamsize>(png.size()));
}
}  // namespace

GOC_TEST(hires_attach_and_blit) {
    const fs::path root = fs::temp_directory_path() / "goc_hires_test_pack";
    fs::remove_all(root);
    const fs::path dir = root / "Graphics" / "Map Graphics" / "t.tyl";
    const Rgba red{255, 0, 0, 255}, blue{0, 0, 255, 255};
    write_png(dir / "tile_0000.png", 4, 4, std::vector<Rgba>(16, blue));
    write_png(dir / "tile_0001.png", 3, 3, std::vector<Rgba>(9, blue));  // wrong size
    // tile 2 has no PNG at all.

    TileBank bank = TileBank::decode_fixed(std::vector<std::uint8_t>(12, 1), 2, 2,
                                           goc::assets::Palette{});
    EXPECT_EQ(bank.size(), 3u);
    for (auto& t : bank.mutable_tiles()) t.pixels.assign(4, red);

    goc::assets::hires::configure("");
    EXPECT_EQ(goc::assets::hires::attach(bank, "Graphics/Map Graphics/t.tyl"), 0u);  // off
    goc::assets::hires::configure(root.string());
    EXPECT_EQ(goc::assets::hires::attach(bank, "Graphics/Map Graphics/t.tyl"), 3u);   // linked, read lazily
    EXPECT_EQ(bank[0].hi_scale, 0);
    EXPECT(goc::assets::hires::ensure(bank[0]));
    EXPECT_EQ(bank[0].hi_scale, 2);
    EXPECT(!goc::assets::hires::ensure(bank[1]));   // wrong size: unusable
    EXPECT(!goc::assets::hires::ensure(bank[2]));   // no PNG

    goc::present::Framebuffer fb;
    fb.w = fb.h = 8;
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    fb.blit_scaled(bank[0], 0, 0, 2.0f);   // zoomed: hi-res (blue)
    EXPECT(fb.px[0].b == 255 && fb.px[0].r == 0);
    EXPECT(fb.px[3 * 8 + 3].b == 255);
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    fb.blit_scaled(bank[0], 0, 0, 1.0f);   // zoom 1: original (red)
    EXPECT(fb.px[0].r == 255 && fb.px[0].b == 0);
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    fb.blit_scaled(bank[1], 0, 0, 2.0f);   // no twin: original (red)
    EXPECT(fb.px[0].r == 255 && fb.px[0].b == 0);

    // Stretch blit (menu): a bigger destination samples the twin.
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    goc::game::ui::draw_tile_scaled(fb, bank[0], 0, 0, 4, 4);
    EXPECT(fb.px[0].b == 255 && fb.px[0].r == 0);
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    goc::game::ui::draw_tile_scaled(fb, bank[0], 0, 0, 2, 2);   // not enlarged: original
    EXPECT(fb.px[0].r == 255);

    // Sprite banks: frame_NNNN.png, empty frames skipped.
    write_png(root / "Graphics" / "s.spr" / "frame_0000.png", 4, 4, std::vector<Rgba>(16, blue));
    goc::assets::SpriteBank sb;
    goc::assets::Sprite sp;
    sp.w = sp.h = 2;
    sp.pixels.assign(4, red);
    sb.append(sp);
    goc::assets::Sprite empty;
    sb.append(empty);
    EXPECT_EQ(goc::assets::hires::attach(sb, "Graphics/s.spr"), 1u);   // empty frame skipped
    EXPECT(goc::assets::hires::ensure(sb[0]));
    EXPECT_EQ(sb[0].hi_scale, 2);
    EXPECT(!goc::assets::hires::ensure(sb[1]));
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    goc::game::ui::draw_sprite_scaled(fb, sb[0], 0, 0, 4, 4);
    EXPECT(fb.px[0].b == 255);

    // A clipped title-bar tile keeps its twin (was a 1x dithered patch beside 2x tiles).
    fb.px.assign(64, Rgba{0, 0, 0, 255});
    goc::game::ui::draw_sprite_clipped(fb, sb[0], 0, 0, 2, 2);   // clip_right = 2 px -> 1 source column
    EXPECT(fb.px[0].b == 255 && fb.px[0].r == 0);
    EXPECT(fb.px[1].b == 255);
    EXPECT(fb.px[2].b == 0);                                      // beyond the clip: untouched

    // Page BMP: <name>.png beside the pack's Graphics/Menu folder.
    write_png(root / "Graphics" / "Menu" / "P.png", 4, 4, std::vector<Rgba>(16, blue));
    goc::assets::Bmp8 bm;
    bm.image.w = bm.image.h = 2;
    bm.image.pixels.assign(4, red);
    EXPECT(goc::assets::hires::attach(bm, "Graphics/Menu/P.bmp"));
    EXPECT_EQ(bm.image.hi_scale, 2);

    goc::assets::hires::configure("");
    fs::remove_all(root);
}
