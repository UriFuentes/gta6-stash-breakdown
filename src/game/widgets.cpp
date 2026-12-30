#include "game/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace widgets {

std::uintptr_t parentOf(std::uintptr_t w) {
  std::uintptr_t p = 0;
  return readAt(w + widget::kParent, p) ? p : 0;
}

std::vector<std::uintptr_t> childrenOf(std::uintptr_t w) {
  // Whatever class it is: only pointers to widgets that name this one as their parent count.
  auto keepChildren = [w](std::vector<std::uintptr_t>& v) {
    std::erase_if(v, [w](std::uintptr_t c) { return !c || parentOf(c) != w; });
  };
  std::uint32_t count = 0;
  std::uintptr_t list = 0;
  std::vector<std::uintptr_t> v;
  if (readAt(w + widget::kChildCount, count) && readAt(w + widget::kChildren, list) && list &&
      count > 0 && count <= 512) {
    v.resize(count);
    if (!safeCopy(v.data(), reinterpret_cast<const void*>(list), v.size() * 8)) v.clear();
    keepChildren(v);
  }
  if (v.empty()) {
    v.resize(3);
    if (!safeCopy(v.data(), reinterpret_cast<const void*>(w + widget::kContent), v.size() * 8))
      v.clear();
    keepChildren(v);
  }
  return v;
}

bool isText(std::uintptr_t w, std::uintptr_t base) {
  const std::uint32_t c = classOf(w, base);
  return c == rva::kTextVtable || c == rva::kPagedTextVtable;
}

std::uintptr_t childNamed(std::uintptr_t panel, std::uint32_t name) {
  for (std::uintptr_t c : childrenOf(panel)) {
    std::uint32_t hash = 0;
    if (readAt(c + widget::kNameHash, hash) && hash == name) return c;
  }
  return 0;
}

bool isNamed(std::uintptr_t w, std::span<const std::uint32_t> names) {
  for (std::uint32_t want : names) {
    std::uint32_t name = 0;
    const std::uintptr_t p = parentOf(w);
    if (!p || !readAt(w + widget::kNameHash, name) || name != want) return false;
    const auto children = childrenOf(p);
    if (std::ranges::find(children, w) == children.end()) return false;
    w = p;
  }
  return true;
}

bool isShown(std::uintptr_t w) {
  std::uint8_t v = 0;
  return readAt(w + widget::kShown, v) && v == 1;
}

std::array<float, 2> sizeOf(std::uintptr_t w) {
  std::array<float, 2> s{};
  if (!readAt(w + widget::kSize, s) || !std::isfinite(s[0]) || !std::isfinite(s[1])) return {};
  return s;
}

int opacityOf(std::uintptr_t w) {
  std::int8_t v = -1;
  return readAt(w + widget::kOpacity, v) && v >= 0 ? std::min<int>(v, 100) : 100;
}

std::uint32_t classOf(std::uintptr_t w, std::uintptr_t base) {
  std::uintptr_t table = 0;
  if (!readAt(w, table) || table < base || table - base > 0xFFFFFFFF) return 0;
  return static_cast<std::uint32_t>(table - base);
}

std::string describe(std::uintptr_t w, std::uintptr_t base) {
  std::uint32_t name = 0;
  readAt(w + widget::kNameHash, name);
  const auto size = sizeOf(w);
  char b[80];
  std::snprintf(b, sizeof b, "%07X/%08X %.0fx%.0f%s", classOf(w, base), name, size[0], size[1],
                isShown(w) ? "" : " hidden");
  return b;
}

std::string chain(std::uintptr_t w, std::uintptr_t base, int levels) {
  std::string s;
  for (int i = 0; w && i < levels; ++i, w = parentOf(w)) s += (i ? " < " : "") + describe(w, base);
  return s;
}

std::uint64_t placeOf(std::uintptr_t w) {
  std::uint64_t h = 1469598103934665603ull;
  for (int i = 0; w && i < 4; ++i, w = parentOf(w)) {
    std::uint32_t name = 0;
    readAt(w + widget::kNameHash, name);
    h = (h ^ name) * 1099511628211ull;
  }
  return h;
}

std::uint32_t labelOf(std::uintptr_t w) {
  std::uint32_t label = 0;
  return readAt(w + widget::kLabel, label) ? label : 0;
}

std::string readString(std::uintptr_t at) {
  char s[128]{};
  for (std::size_t i = 0; i < sizeof s; ++i) {
    if (!readAt(at + i, s[i])) return {};
    if (!s[i]) return std::string(s, i);
  }
  return {};
}

}  // namespace widgets
