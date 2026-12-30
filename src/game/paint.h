#pragma once
#include <cstdint>

#include "core/shape_path.h"

// Paints a drawing inside a game shape widget, and gives game text widgets a colour of our own.
// Both kinds get their own copy of their class table with the render entry replaced, so no
// other widget is affected.

struct PaintFns {
  void (*widgetRender)(void* widget, void* node);
  void (*textRender)(void* widget, void* node);
  void (*setNodeColour)(void* node, std::uint32_t argb);
  std::uint8_t (*nodeValid)(void* node);
  void (*reserveBytes)(void* vec, std::uint64_t capacity);
  void (*growFills)(void* vec, void* same, std::uint64_t count);
  void (*growStrokes)(void* vec, void* same, std::uint64_t count);
  void (*setNodePath)(void* node, void* path);
  void (*setNumber)(void* node, const char* property, double value, std::uint8_t always);
  std::uintptr_t shapeAllocator = 0;  // address of the allocator pointer
  std::uintptr_t pathVtable = 0;
};

// Before the first widget is adopted. False if a class table is not the expected one.
bool paintInit(const PaintFns& fns, std::uintptr_t shapeVtable, std::uintptr_t shapeRender,
               std::uintptr_t textVtable);

bool paintAdoptShape(std::uintptr_t widget);
bool paintAdoptText(std::uintptr_t widget);

// What the shape shows from its next repaint on. Any thread.
void paintSet(Drawing drawing);
// Times the shape was repainted. Any thread.
std::uint32_t paintCount();

// The border around the characters of a text.
struct TextOutline {
  float width = 0;  // on the scale of the font size; 0 = none
  float miter = 3;
  std::uint32_t flags = 0;
  std::uint32_t argb = 0xFF000000;
  bool operator==(const TextOutline&) const = default;
};
// What our money texts get from their next repaint on. Any thread.
void paintSetOutline(const TextOutline& outline);

// The colour of our money texts: the grey of the reserve ammo.
inline constexpr std::uint32_t kMoneyGrey = 0x00ABABAB;

// A path object holding the drawing, made from the game's own allocations; null if that
// failed. The node takes ownership.
void* makeGamePath(const Drawing& drawing);
