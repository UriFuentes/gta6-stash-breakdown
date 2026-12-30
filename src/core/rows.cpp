#include "core/rows.h"

#include <algorithm>
#include <span>

#include "core/icon_art.h"

namespace rows {
namespace {

// Measured in the mockup, from the middle of the total's right edge.
constexpr float kTop = 34;
constexpr float kBagDisc = 16.5f;  // radius of the bag icon's dark circle

constexpr std::uint32_t kWhite = 0xFFFFFFFF;
constexpr std::uint32_t kDisc = 0xFF303030;
constexpr std::uint32_t kOutline = 0xFF0D0D0F;

std::span<const icon_art::Step> art(Kind k) {
  if (k == kNarcotics) return icon_art::kPill;
  if (k == kJewelry) return icon_art::kGem;
  return icon_art::kCash;
}

void paint(ShapePainter& p, std::span<const icon_art::Step> steps, float x, float y, float k,
           std::uint32_t solid, std::uint32_t hole, float outline) {
  for (const icon_art::Step& s : steps) {
    const float* a = s.a;
    switch (s.op) {
      case 'S': p.layer(solid, outline > 0 ? solid : 0, outline); break;
      // A hole is painted over in the colour behind the icon.
      case 'H': p.layer(hole); break;
      case 'M': p.move(x + a[0] * k, y + a[1] * k); break;
      case 'L': p.line(x + a[0] * k, y + a[1] * k); break;
      case 'Q': p.quad(x + a[0] * k, y + a[1] * k, x + a[2] * k, y + a[3] * k); break;
    }
  }
}

}  // namespace

Layout layout(const Values& values, const Settings& s) {
  Layout l;
  const float text = static_cast<float>(s.textPercent) / 100;
  l.iconRadius = kBagDisc * static_cast<float>(s.iconPercent) / 100;
  l.discRadius = s.circle ? l.iconRadius * static_cast<float>(s.circlePercent) / 100 : l.iconRadius;
  const float reach = std::max(l.iconRadius, l.discRadius);
  l.iconX = kRingCentre + s.offsetX;
  // Large icons push the amounts further left.
  l.textRight = std::min(s.offsetX, l.iconX - reach - 6 - 4 * text);
  const float height = std::max(2 * l.iconRadius, kTotalCap * text);
  // The circles do not push the rows apart, but the box has to hold them.
  const float over = std::max(0.0f, reach - height / 2);
  float y = kTop + s.offsetY;
  l.top = y - over;
  for (int k = 0; k < kKinds; ++k) {
    if (values[k] == 0 && s.hideZero) continue;
    l.rows.push_back({static_cast<Kind>(k), y + height / 2});
    y += height + s.gap;
  }
  l.bottom = l.rows.empty() ? l.top : y - s.gap + over;
  // The outline drawn where there is no dark circle needs a little room.
  l.left = l.iconX - reach - 4;
  l.right = l.iconX + reach + 4;
  return l;
}

Drawing draw(const Layout& l, const Settings& s, float unit) {
  ShapePainter p;
  for (const Row& r : l.rows) {
    const float x = (l.iconX - l.left) * unit, y = (r.centreY - l.top) * unit;
    const float k = l.iconRadius / icon_art::kIconDisc * unit;
    if (s.circle) {
      p.layer(kDisc);
      p.circle(x, y, l.discRadius * unit);
    } else {
      paint(p, art(r.kind), x, y, k, kOutline, kOutline, 4 * k);
    }
    paint(p, art(r.kind), x, y, k, kWhite, s.circle ? kDisc : kOutline, 0);
  }
  return p.finish();
}

}  // namespace rows
