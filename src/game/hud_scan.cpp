#include "game/hud_scan.h"

#include <algorithm>
#include <vector>

#include "game/addresses.h"
#include "game/widgets.h"

namespace {
constexpr std::uint64_t kEveryMs = 1000;
constexpr std::size_t kMaxWidgets = 4000;
constexpr std::size_t kMaxLines = 150;
}  // namespace

void HudScan::tick(std::uintptr_t inside, std::uint64_t nowMs) {
  if (nowMs < nextMs_) return;
  nextMs_ = nowMs + kEveryMs;
  bagRing_ = 0;
  std::uintptr_t root = inside;
  for (int i = 0; i < 64; ++i) {
    const std::uintptr_t p = widgets::parentOf(root);
    if (!p) break;
    root = p;
  }
  std::vector<std::uintptr_t> todo{root};
  for (std::size_t i = 0; i < todo.size(); ++i) {
    const std::uintptr_t w = todo[i];
    if (!widgets::isShown(w)) continue;
    const bool ring = widgets::classOf(w, base_) == rva::kRingVtable;
    if (ring && !bagRing_ && widgets::isNamed(w, hud::kBagRing)) bagRing_ = w;
    std::string text;
    if (!ring && widgets::isText(w, base_)) {
      text = textOf_(w);
      texts_.note(w, text);
    } else {
      for (std::uintptr_t c : widgets::childrenOf(w))
        if (todo.size() < kMaxWidgets) todo.push_back(c);
    }
    const bool number = text.find_first_of("0123456789") != std::string::npos;
    if ((!ring && !number) || seen_.size() >= kMaxLines ||
        !seen_.insert(widgets::placeOf(w)).second)
      continue;
    log_((ring ? "on screen: ring in " : "on screen: \"" + text + "\" in ") +
         widgets::chain(w, base_, 12));
  }
  if (!saidSize_) log_("HUD tree: " + std::to_string(todo.size()) + " widgets");
  saidSize_ = true;
}
