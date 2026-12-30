#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/shape_path.h"

// The rows under the stash bag total. Lengths are the mockup's: the total's capitals are
// kTotalCap high. Positions are from the middle of the total's right edge, y down. The icons are
// in line with the bag icon, the amounts end where the total does.
namespace rows {

inline constexpr float kTotalCap = 27.1f;
// The green ring around the bag icon, right of the total and level with it.
inline constexpr float kRingCentre = 37;
inline constexpr float kRingSize = 44.4f;

enum Kind { kNarcotics, kJewelry, kMarkedBills, kKinds };
using Values = std::array<std::int64_t, kKinds>;

struct Settings {
  int textPercent = 70;  // of the total's text
  int iconPercent = 75;  // of the bag icon
  int circlePercent = 105;  // of the size that suits the icon, which itself stays as it is
  int borderPercent = 100;  // of the border the game puts around its numbers
  float gap = 6;
  bool circle = true;
  bool hideZero = true;
  float offsetX = 0, offsetY = 0;
  bool operator==(const Settings&) const = default;
};

struct Row {
  Kind kind;
  float centreY;
};
struct Layout {
  std::vector<Row> rows;
  float textRight = 0;  // every money text ends here
  float iconX = 0, iconRadius = 0;
  float discRadius = 0;  // of the circle drawn; the icon's own when there is none
  float left = 0, top = 0, right = 0, bottom = 0;  // the box of the icons
};
Layout layout(const Values& values, const Settings& settings);

// The icons, relative to the layout's box, `unit` UI units to one mockup length.
Drawing draw(const Layout& layout, const Settings& settings, float unit);

}  // namespace rows
