// A match runs the city on every player's computer, so the sums the simulation does with fractions must
// come out the same on Windows, Linux and macOS, on Intel and Apple processors. No game files needed: this is the
// one part of that question a computer without them can answer. The numbers are Windows'.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "data/xtx/vehicle_script.h"
#include "test_framework.h"

namespace {

struct Sum {
    std::uint64_t h = 14695981039346656037ull;
    void add(std::uint64_t v) {
        for (int i = 0; i < 8; ++i) h = (h ^ ((v >> (8 * i)) & 0xFF)) * 1099511628211ull;
    }
    void add(int v) { add(static_cast<std::uint64_t>(static_cast<std::int64_t>(v))); }
    void add(double v) { add(std::bit_cast<std::uint64_t>(v)); }
};
// Kept from the compiler, or it would do the sums itself.
template <class T> T now(T v) {
    volatile T x = v;
    return x;
}

}  // namespace

// The distances of orders, fights, cars and the police: 96 steps to a square, cut to a whole number.
GOC_TEST(mp_same_sums_distances) {
    Sum s;
    for (int dx = -6000; dx <= 6000; dx += 37)
        for (int dy = -6000; dy <= 6000; dy += 41) {
            const double x = now(dx), y = now(dy);
            const double d = std::sqrt(x * x + y * y);
            s.add(d);
            s.add(static_cast<int>(d));
            if (dx || dy) {   // a man who flees: fifteen squares away from the others
                const double scale = 15.0 / d;
                s.add(static_cast<int>(std::round(x * scale)));
                s.add(static_cast<int>(std::round(y * scale)));
            }
        }
    std::printf("  distances %016llx\n", static_cast<unsigned long long>(s.h));
    EXPECT_EQ(s.h, 0x3ed617e6a32ac00dull);
}

// a * b + c in one step (which Apple's processors can do) rounds once instead of twice.
GOC_TEST(mp_same_sums_products) {
    Sum s;
    const double k012 = now(0.12), k988 = now(9.88), k96 = now(96.0);
    for (int i = 0; i < 40000; ++i) {
        const double v = now(i), base = now(1000 + i % 977), income = now(i * 7 % 90001);
        s.add(v * k012 + k988);
        s.add((income / base - (v * k012 + k988)) * base);   // the FBI's suspicion of an income
        s.add(k96 * v + base);
    }
    std::printf("  products %016llx\n", static_cast<unsigned long long>(s.h));
    EXPECT_EQ(s.h, 0x2b4d272bb27f074aull);
}

// The cars' slopes: the only table the simulation makes with a function of the system's maths library.
GOC_TEST(mp_same_sums_slopes) {
    Sum s;
    for (const std::int32_t v : goc::data::vehicle_tan16()) s.add(static_cast<int>(v));
    std::printf("  slopes %016llx\n", static_cast<unsigned long long>(s.h));
    EXPECT_EQ(s.h, 0x91300b40a875cf80ull);
}
