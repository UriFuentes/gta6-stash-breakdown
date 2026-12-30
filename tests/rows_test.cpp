#include <gtest/gtest.h>

#include <algorithm>

#include "core/rows.h"
#include "drawing_reader.h"

TEST(Rows, EveryCategoryInOrderAndEvenlySpaced) {
  const auto l = rows::layout({100, 200, 300}, {});
  ASSERT_EQ(l.rows.size(), 3u);
  for (int i = 0; i < 3; ++i) EXPECT_EQ(l.rows[i].kind, i);
  // Icon 75% of the bag's disc, gap 6; the first row starts 34 below the total's middle.
  EXPECT_NEAR(l.rows[1].centreY - l.rows[0].centreY, 2 * 16.5f * 0.75f + 6, 0.01);
  EXPECT_NEAR(l.rows[0].centreY, 34 + 16.5f * 0.75f, 0.01);
  EXPECT_NEAR(l.discRadius, 16.5f * 0.75f * 1.05f, 0.01);
  EXPECT_FLOAT_EQ(l.rows[1].centreY - l.rows[0].centreY, l.rows[2].centreY - l.rows[1].centreY);
  EXPECT_LT(l.textRight, l.iconX - l.iconRadius);
}

TEST(Rows, ZeroRowsCloseUpUnlessAskedFor) {
  rows::Settings s;
  const auto l = rows::layout({0, 200, 0}, s);
  ASSERT_EQ(l.rows.size(), 1u);
  EXPECT_EQ(l.rows[0].kind, rows::kJewelry);
  EXPECT_FLOAT_EQ(l.rows[0].centreY, rows::layout({5, 0, 0}, s).rows[0].centreY);
  EXPECT_TRUE(rows::layout({}, s).rows.empty());
  s.hideZero = false;
  EXPECT_EQ(rows::layout({}, s).rows.size(), 3u);
}

TEST(Rows, SettingsMoveAndSize) {
  rows::Settings s;
  const auto a = rows::layout({1, 1, 1}, s);
  s.offsetX = 10;
  s.offsetY = -4;
  const auto b = rows::layout({1, 1, 1}, s);
  EXPECT_NEAR(b.textRight, a.textRight + 10, 1e-4);
  EXPECT_FLOAT_EQ(b.iconX, a.iconX + 10);
  EXPECT_FLOAT_EQ(b.top, a.top - 4);
  s.iconPercent = 100;
  EXPECT_FLOAT_EQ(rows::layout({1, 1, 1}, s).iconRadius, 16.5f);
}

TEST(Rows, IconsAreUnderTheBagIconAndAmountsUnderTheTotal) {
  rows::Settings s;
  for (const int size : {20, 75, 150}) {
    s.iconPercent = size;
    const auto l = rows::layout({1, 1, 1}, s);
    EXPECT_FLOAT_EQ(l.iconX, rows::kRingCentre);
    EXPECT_FLOAT_EQ((l.left + l.right) / 2, rows::kRingCentre);
    EXPECT_LT(l.textRight, l.iconX - l.iconRadius);
    EXPECT_LE(l.textRight, 0);
    if (size <= 75) EXPECT_FLOAT_EQ(l.textRight, 0);
  }
}

TEST(Rows, TheCircleSizeLeavesIconsAndRowsWhereTheyAre) {
  rows::Settings s;
  s.circlePercent = 100;
  const auto a = rows::layout({1, 1, 1}, s);
  s.circlePercent = 200;
  const auto b = rows::layout({1, 1, 1}, s);
  EXPECT_FLOAT_EQ(b.discRadius, 2 * a.discRadius);
  EXPECT_FLOAT_EQ(b.iconRadius, a.iconRadius);
  EXPECT_FLOAT_EQ(b.iconX, a.iconX);
  for (int i = 0; i < 3; ++i) EXPECT_FLOAT_EQ(b.rows[i].centreY, a.rows[i].centreY);
  EXPECT_LT(b.textRight, b.iconX - b.discRadius);
}

TEST(Rows, TheDrawingStaysInItsBoxAndHasTheRightColours) {
  for (const int size : {0, 50, 105, 200}) {
    const bool circle = size > 0;
    rows::Settings s;
    s.circle = circle;
    if (circle) s.circlePercent = size;
    const auto l = rows::layout({1, 1, 1}, s);
    const float unit = 1.7f;
    const Drawing d = rows::draw(l, s, unit);
    const float w = (l.right - l.left) * unit, h = (l.bottom - l.top) * unit;
    for (const auto& p : readDrawing(d))
      for (const auto& c : p.commands) {
        const int n = c.op == 'Q' ? 2 : 0;
        EXPECT_GE(c.v[n], -0.1f);
        EXPECT_LE(c.v[n], w + 0.1f);
        EXPECT_GE(c.v[n + 1], -0.1f);
        EXPECT_LE(c.v[n + 1], h + 0.1f);
      }
    EXPECT_EQ(std::ranges::count(d.fills, 0xFF26F7DBu), 0);  // no green line
    EXPECT_EQ(std::ranges::count(d.fills, 0xFF303030u) > 0, circle);
  }
}
