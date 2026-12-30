#include <gtest/gtest.h>

#include <cmath>

#include "drawing_reader.h"

TEST(ShapePath, LayersCarryTheirOwnStyles) {
  ShapePainter p;
  p.layer(0xFF112233, 0xFF445566, 3);
  p.roundedRect(10, 20, 30, 40, 5);
  p.layer(0, 0xFF778899, 2);
  p.move(1, 2), p.line(3, 4);
  p.move(5, 6), p.quad(7, 8, 9, 10);
  const Drawing d = p.finish();
  EXPECT_EQ(d.fills, std::vector<std::uint32_t>{0xFF112233});
  ASSERT_EQ(d.strokes.size(), 2u);
  EXPECT_EQ(d.strokes[0].width, 60);
  EXPECT_EQ(d.strokes[1].argb, 0xFF778899);
  const auto r = readDrawing(d);
  ASSERT_EQ(r.size(), 3u);
  EXPECT_TRUE(r[0].newLayer && r[1].newLayer && !r[2].newLayer);
  EXPECT_EQ(r[0].fill, 1);
  EXPECT_EQ(r[0].stroke, 1);
  EXPECT_EQ(r[1].fill, 0);
  EXPECT_EQ(r[2].stroke, 2);
  EXPECT_EQ(r[2].commands[1].v[3], 10);
}

TEST(ShapePath, FilledShapesAreClosed) {
  ShapePainter p;
  p.layer(0xFF000000);
  p.move(0, 0), p.line(10, 0), p.line(10, 10);
  const auto r = readDrawing(p.finish());
  const auto& last = r.at(0).commands.back();
  EXPECT_EQ(last.v[0], 0);
  EXPECT_EQ(last.v[1], 0);
}

TEST(ShapePath, ArcsStayOnTheCircle) {
  ShapePainter p;
  p.layer(0, 0xFFFFFFFF, 1);
  p.arc(50, 60, 45, 45, 135, 405);
  const auto r = readDrawing(p.finish());
  float x = 0, y = 0;
  for (const auto& c : r.at(0).commands) {
    if (c.op == 'Q') {  // the middle of each piece is where a curve strays most
      const float mx = (x + 2 * c.v[0] + c.v[2]) / 4, my = (y + 2 * c.v[1] + c.v[3]) / 4;
      EXPECT_NEAR(std::hypot(mx - 50, my - 60), 45, 0.15);
      x = c.v[2], y = c.v[3];
    } else {
      x = c.v[0], y = c.v[1];
    }
    EXPECT_NEAR(std::hypot(x - 50, y - 60), 45, 0.01);
  }
  EXPECT_NEAR(x, 50 + 45 * std::sqrt(0.5f), 0.01);
  EXPECT_NEAR(y, 60 + 45 * std::sqrt(0.5f), 0.01);
}
