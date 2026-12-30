#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Read-only looks at the game's widget tree. Bad pointers give empty answers.
namespace widgets {

struct Rect {
  float x = 0, y = 0, w = 0, h = 0;
  bool contains(const Rect& r) const {
    return r.x >= x && r.y >= y && r.x + r.w <= x + w && r.y + r.h <= y + h;
  }
};

std::uintptr_t parentOf(std::uintptr_t w);
// Works for every kind of container; empty for the rest.
std::vector<std::uintptr_t> childrenOf(std::uintptr_t panel);
// Whether `w` and what it is in have these names, innermost first, each still being a child of
// the next.
bool isNamed(std::uintptr_t w, std::span<const std::uint32_t> names);
std::uintptr_t childNamed(std::uintptr_t panel, std::uint32_t name);
bool isShown(std::uintptr_t w);
std::array<float, 2> sizeOf(std::uintptr_t w);  // on the widget's own scale
int opacityOf(std::uintptr_t w);                // percent
// The class table's address relative to the game image.
std::uint32_t classOf(std::uintptr_t w, std::uintptr_t base);
bool isText(std::uintptr_t w, std::uintptr_t base);
// "class/name WxH" for the log.
std::string describe(std::uintptr_t w, std::uintptr_t base);
// The widget and what it is in, innermost first, up to `levels` of them.
std::string chain(std::uintptr_t w, std::uintptr_t base, int levels);
// The same number for widgets of the same name in parents of the same names.
std::uint64_t placeOf(std::uintptr_t w);
// The name of the label a text shows, or 0 if it was set as a plain string.
std::uint32_t labelOf(std::uintptr_t w);
// Up to 127 characters; longer or unreadable gives nothing.
std::string readString(std::uintptr_t at);

}  // namespace widgets
