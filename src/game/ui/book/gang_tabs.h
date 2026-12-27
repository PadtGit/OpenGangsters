// The original's pages have four gang tabs, one for each of its colours. In a custom game with more gangs they show
// four at a time: colours 1 to 4 and, after a press on the switch, 5 to 8. The second four use the blue gang's
// pictures in their own colours.
#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>

#include "game/ui/book/book_page.h"
#include "game/ui/book/book_paint.h"
#include "game/ui/widget.h"

namespace goc::game::ui::book {

inline constexpr int kGangSwitchId = 5610;

bool more_gangs(const BookContext& bx);              // more than the original's four
int gang_tab_row(const BookContext& bx, int tab);    // the colour row that tab 0 to 3 stands for now
void show_gang_row(const BookContext& bx, int row);  // turns the tabs to the four that `row` is one of

// The switch at `at`: a plate with a page arrow. Nothing in a game with four gangs. `turned` runs after it.
void gang_switch_layout(const BookContext& bx, const PageSpace& ps, WidgetList& wl, const B& at,
                        std::function<void()> turned = {});
void gang_switch_draw(const BookContext& bx, const BookPaint& p, const B& at, float mx, float my);
void gang_switch_arrow(const BookContext& bx, const BookPaint& p, WidgetRect r, float mx, float my);

// Where picture `fr` lands when it is drawn at window position (x, y) with its hot spot.
WidgetRect picture_rect(const BookPaint& p, const std::optional<assets::SpriteBank>& bank, std::size_t fr, int x, int y);

// Draws colour row `row`'s picture of a red, green, blue, orange group: `red` is the first, the others are `step` apart.
void put_gang_picture(const BookPaint& p, const std::optional<assets::SpriteBank>& bank, std::size_t red, int row, int x,
                      int y, std::size_t step = 1);

// After a strip with the four tabs is drawn: the second four in their places. `tabs`: the same piece of each tab.
void second_gang_tabs(const BookPaint& p, const std::array<WidgetRect, 4>& tabs);

// The blue parts of a piece of the frame in the colour of `row`.
void blue_to_gang(present::Framebuffer& fb, const WidgetRect& r, int row);

}  // namespace goc::game::ui::book
