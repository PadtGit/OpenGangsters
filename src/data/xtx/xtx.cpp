#include "data/xtx/xtx.h"

namespace goc::data {

std::vector<std::uint8_t> xtx_transform(const std::vector<std::uint8_t>& data) {
    static constexpr std::uint8_t kKey[4] = {0xAF, 0xDE, 0xDE, 0xFA};  // 0xFADEDEAF LE
    const std::size_t n = data.size();
    const std::size_t full = (n / 4) * 4;
    std::vector<std::uint8_t> out(n);
    for (std::size_t i = 0; i < full; ++i) {
        out[i] = static_cast<std::uint8_t>(data[i] ^ kKey[i & 3]);
    }
    // REPORT-01 (GitHub #10): the tail loop @0x7015C8 (`mov cl, [eax]; dec edi; not cl;
    // mov [eax], cl; jnz`) never steps eax, so it complements the FIRST left-over byte once for
    // each of the 1..3 left over: odd = that byte complemented, even = plain, and the bytes after
    // it are plain. The shipped files are written so (LastWeekReport.xtx ends in a plain "s.").
    for (std::size_t i = full; i < n; ++i) out[i] = data[i];
    if (((n - full) & 1) != 0) out[full] = static_cast<std::uint8_t>(~data[full]);
    return out;
}

}  // namespace goc::data
