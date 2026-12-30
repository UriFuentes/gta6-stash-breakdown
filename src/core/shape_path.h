#pragma once
#include <cstdint>
#include <vector>

// A vector drawing in the UI's own packed path format: layers, painted in order, each holding
// one fill and/or stroke. Input is in UI units; the packed coordinates are twentieths of one.
struct Drawing {
  struct Stroke {
    float width = 0;  // twentieths
    std::uint32_t argb = 0;
    bool operator==(const Stroke&) const = default;
  };
  std::vector<std::uint32_t> fills;
  std::vector<Stroke> strokes;
  std::vector<std::uint8_t> bytes;

  bool operator==(const Drawing&) const = default;
};

class ShapePainter {
 public:
  // Starts a layer over everything drawn so far. Colours are ARGB; 0 = none.
  void layer(std::uint32_t fillArgb, std::uint32_t strokeArgb = 0, float strokeWidth = 0);

  void move(float x, float y);
  void line(float x, float y);
  void quad(float cx, float cy, float x, float y);
  // Degrees, clockwise from 3 o'clock. Joins the open line, if any, with a straight one.
  void arc(float cx, float cy, float rx, float ry, float fromDeg, float toDeg);
  void circle(float cx, float cy, float r) { move(cx + r, cy), arc(cx, cy, r, r, 0, 360); }
  void roundedRect(float x, float y, float w, float h, float r);

  Drawing finish();

 private:
  void endPath();
  void op(std::uint8_t code);
  void coords(float x, float y);

  Drawing d_;
  std::uint8_t style_[3]{};
  bool filled_ = false;
  bool newLayer_ = false;
  bool open_ = false;
  float startX_ = 0, startY_ = 0, x_ = 0, y_ = 0;
};
