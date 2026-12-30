#include "core/shape_path.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <numbers>
#include <utility>

namespace {

constexpr float kTwips = 20.0f;

// Path bytes.
constexpr std::uint8_t kNewLayer = 0, kNewPath = 1, kMove = 2, kLine = 3, kQuad = 4, kEndPath = 6;
// Small style indices are stored shifted; the low two bits say how many bytes follow.
constexpr std::uint8_t styleIndex(std::size_t i) { return static_cast<std::uint8_t>(i << 2); }

}  // namespace

void ShapePainter::op(std::uint8_t code) { d_.bytes.push_back(code); }

void ShapePainter::coords(float x, float y) {
  const float v[2]{x * kTwips, y * kTwips};
  std::uint8_t b[sizeof v];
  std::memcpy(b, v, sizeof v);
  d_.bytes.insert(d_.bytes.end(), std::begin(b), std::end(b));
}

void ShapePainter::layer(std::uint32_t fillArgb, std::uint32_t strokeArgb, float strokeWidth) {
  endPath();
  style_[0] = style_[2] = 0;
  if (fillArgb) {
    d_.fills.push_back(fillArgb);
    style_[0] = styleIndex(d_.fills.size());  // 1-based
  }
  if (strokeArgb && strokeWidth > 0) {
    d_.strokes.push_back({strokeWidth * kTwips, strokeArgb});
    style_[2] = styleIndex(d_.strokes.size());
  }
  filled_ = fillArgb != 0;
  newLayer_ = true;
}

void ShapePainter::endPath() {
  if (!open_) return;
  if (filled_ && (x_ != startX_ || y_ != startY_)) line(startX_, startY_);
  op(kEndPath);
  open_ = false;
}

void ShapePainter::move(float x, float y) {
  endPath();
  if (newLayer_) op(kNewLayer);
  newLayer_ = false;
  op(kNewPath);
  d_.bytes.insert(d_.bytes.end(), std::begin(style_), std::end(style_));
  op(kMove);
  coords(x, y);
  startX_ = x_ = x;
  startY_ = y_ = y;
  open_ = true;
}

void ShapePainter::line(float x, float y) {
  op(kLine);
  coords(x, y);
  x_ = x;
  y_ = y;
}

void ShapePainter::quad(float cx, float cy, float x, float y) {
  op(kQuad);
  coords(cx, cy);
  coords(x, y);
  x_ = x;
  y_ = y;
}

void ShapePainter::arc(float cx, float cy, float rx, float ry, float fromDeg, float toDeg) {
  constexpr float kRad = std::numbers::pi_v<float> / 180.0f;
  const int parts = std::max(1, static_cast<int>(std::ceil(std::abs(toDeg - fromDeg) / 45.0f)));
  const float step = (toDeg - fromDeg) * kRad / static_cast<float>(parts);
  const float reach = 1.0f / std::cos(step / 2);  // where the tangents of a part meet
  float a = fromDeg * kRad;
  const float sx = cx + rx * std::cos(a), sy = cy + ry * std::sin(a);
  if (!open_)
    move(sx, sy);
  else if (std::hypot(sx - x_, sy - y_) > 0.01f)
    line(sx, sy);
  for (int i = 0; i < parts; ++i, a += step)
    quad(cx + rx * reach * std::cos(a + step / 2), cy + ry * reach * std::sin(a + step / 2),
         cx + rx * std::cos(a + step), cy + ry * std::sin(a + step));
}

void ShapePainter::roundedRect(float x, float y, float w, float h, float r) {
  move(x + r, y);
  arc(x + w - r, y + r, r, r, 270, 360);
  arc(x + w - r, y + h - r, r, r, 0, 90);
  arc(x + r, y + h - r, r, r, 90, 180);
  arc(x + r, y + r, r, r, 180, 270);
}

Drawing ShapePainter::finish() {
  endPath();
  return std::exchange(d_, {});
}
