// The original's pictures come in four gang colours. In a custom game with more gangs the others get the same pictures in
// their own colour: what differs between the red and the blue picture takes it, the rest stays.
#pragma once

#include <initializer_list>
#include <vector>

#include "assets/spr/spr.h"

namespace goc::present {

// The red picture in the colour of colour row `row` (4 to 7).
std::vector<assets::Rgba> in_gang_colour(const std::vector<assets::Rgba>& red, const std::vector<assets::Rgba>& blue,
                                         int row);

// `groups`: the number of the red picture of each red, green, blue, orange group in the bank. Appends for each group its
// pictures in rows 4 to 7, in the same order.
void add_gang_frames(assets::SpriteBank& bank, std::initializer_list<int> groups);

// A pixel of the blue gang's picture as colour row `row` has it: the blue ones take the colour, the others stay.
assets::Rgba blue_in_gang_colour(const assets::Rgba& px, int row);

}  // namespace goc::present
