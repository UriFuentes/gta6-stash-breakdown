#include "game/paint.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <utility>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

constexpr std::size_t kSlots = 76;  // past the last entry of both classes
constexpr std::size_t kRenderSlot = 31;

PaintFns gFns{};
// One entry of type information sits in front.
using Table = std::array<std::uintptr_t, kSlots + 1>;
Table gShapeTable{}, gTextTable{};
std::mutex gDrawingMutex;
Drawing gDrawing;
TextOutline gOutline;
std::atomic<std::uint32_t> gRepaints{0};

// The game's growable array.
struct Vec {
  std::uint8_t* data;
  std::uint64_t size;
  std::uint64_t capacity;
};

struct GameFill {
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
};
struct GameStroke {
  float width;
  float unit;
  std::uint32_t capsAndJoins;  // 0 = round
  float miter;
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
  void* dashes;
};
struct GamePath {
  std::uintptr_t vtable;
  std::int32_t refs;
  std::uint32_t pad0;
  std::uint32_t state;  // 5 = path closed
  std::uint32_t pad1;
  Vec fills;
  Vec strokes;
  Vec* commands;
  std::uint32_t pad2;
  float start[2];
  float last[2];
  std::uint32_t pad3;
  Vec commandStorage;
};
static_assert(sizeof(GameFill) == 0x10 && sizeof(GameStroke) == 0x28 && sizeof(GamePath) == 0x80);
static_assert(offsetof(GamePath, fills) == 0x18 && offsetof(GamePath, strokes) == 0x30 &&
              offsetof(GamePath, commands) == 0x48 && offsetof(GamePath, commandStorage) == 0x68);

void renderShape(void* widget, void* node) {
  gFns.widgetRender(widget, node);
  const auto* w = static_cast<const std::uint8_t*>(widget);
  std::uint32_t dirty = 0;
  std::memcpy(&dirty, w + widget::kDirty, sizeof dirty);
  if (w[widget::kShown] != 1 || !(dirty & widget::kDirtyShape) || !gFns.nodeValid(node)) return;
  Drawing drawing;
  {
    std::lock_guard lock(gDrawingMutex);
    drawing = gDrawing;
  }
  void* path = makeGamePath(drawing);
  if (!path) return;
  gFns.setNodePath(node, nullptr);
  gFns.setNodePath(node, path);
  gRepaints.fetch_add(1, std::memory_order_relaxed);
}

void renderText(void* widget, void* node) {
  gFns.textRender(widget, node);
  // The original has just set the style's colour; ours goes over it.
  const int percent = std::clamp<int>(static_cast<std::int8_t>(
                                          static_cast<const std::uint8_t*>(widget)[widget::kOpacity]),
                                      0, 100);
  gFns.setNodeColour(node, static_cast<std::uint32_t>(percent * 255 / 100) << 24 | kMoneyGrey);
  if (!gFns.nodeValid(node)) return;
  TextOutline o;
  {
    std::lock_guard lock(gDrawingMutex);
    o = gOutline;
  }
  const std::uint32_t alpha = (o.argb >> 24) * static_cast<std::uint32_t>(percent) / 100;
  gFns.setNumber(node, "outline", o.width, 0);
  gFns.setNumber(node, "outlineMiter", o.miter, 0);
  gFns.setNumber(node, "outlineStyleFlags", o.flags, 0);
  // The game hands colours over as signed numbers.
  gFns.setNumber(node, "outlineColor",
                 static_cast<std::int32_t>(alpha << 24 | (o.argb & 0xFFFFFF)), 0);
}

bool copyTable(Table& to, std::uintptr_t from, std::uintptr_t expectedRender, void* render) {
  if (!safeCopy(to.data(), reinterpret_cast<const void*>(from - 8), sizeof to) ||
      to[1 + kRenderSlot] != expectedRender)
    return false;
  to[1 + kRenderSlot] = reinterpret_cast<std::uintptr_t>(render);
  return true;
}

}  // namespace

bool paintInit(const PaintFns& fns, std::uintptr_t shapeVtable, std::uintptr_t shapeRender,
               std::uintptr_t textVtable) {
  gFns = fns;
  return copyTable(gShapeTable, shapeVtable, shapeRender, reinterpret_cast<void*>(&renderShape)) &&
         copyTable(gTextTable, textVtable, reinterpret_cast<std::uintptr_t>(fns.textRender),
                   reinterpret_cast<void*>(&renderText));
}

bool paintAdoptShape(std::uintptr_t widget) {
  return writeAt(widget, reinterpret_cast<std::uintptr_t>(gShapeTable.data() + 1));
}

bool paintAdoptText(std::uintptr_t widget) {
  return writeAt(widget, reinterpret_cast<std::uintptr_t>(gTextTable.data() + 1));
}

void paintSet(Drawing drawing) {
  std::lock_guard lock(gDrawingMutex);
  gDrawing = std::move(drawing);
}

void paintSetOutline(const TextOutline& outline) {
  std::lock_guard lock(gDrawingMutex);
  gOutline = outline;
}

std::uint32_t paintCount() { return gRepaints.load(std::memory_order_relaxed); }

void* makeGamePath(const Drawing& d) {
  std::uintptr_t allocator = 0, vtable = 0, alloc = 0;
  if (d.bytes.empty() || !readAt(gFns.shapeAllocator, allocator) || !readAt(allocator, vtable) ||
      !readAt(vtable + 0x50, alloc))
    return nullptr;
  auto* p = static_cast<GamePath*>(reinterpret_cast<void* (*)(std::uintptr_t, std::uint64_t, void*)>(
      alloc)(allocator, sizeof(GamePath), nullptr));
  if (!p) return nullptr;
  *p = GamePath{};
  p->vtable = gFns.pathVtable;
  p->refs = 1;
  p->commands = &p->commandStorage;

  if (!d.fills.empty()) gFns.growFills(&p->fills, &p->fills, d.fills.size());
  for (std::size_t i = 0; p->fills.data && i < d.fills.size(); ++i)
    reinterpret_cast<GameFill*>(p->fills.data)[i] = {d.fills[i], 0, nullptr};
  if (!d.strokes.empty()) gFns.growStrokes(&p->strokes, &p->strokes, d.strokes.size());
  for (std::size_t i = 0; p->strokes.data && i < d.strokes.size(); ++i)
    reinterpret_cast<GameStroke*>(p->strokes.data)[i] = {
        d.strokes[i].width, 0.05f, 0, 3.0f, d.strokes[i].argb, 0, nullptr, nullptr};
  gFns.reserveBytes(&p->commandStorage, d.bytes.size());
  if (p->commandStorage.data) {
    std::memcpy(p->commandStorage.data, d.bytes.data(), d.bytes.size());
    p->commandStorage.size = d.bytes.size();
  }
  p->state = 5;
  return p;
}
