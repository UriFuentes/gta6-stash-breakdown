#include "game/icon_probe.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <vector>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/widgets.h"

namespace {

constexpr std::array<std::string_view, 3> kWords{"NARCOTICS", "JEWELRY", "MARKED BILLS"};
constexpr std::uint64_t kWaitMs = 700;  // for the list to be filled in
constexpr int kMaxLines = 24;

bool sameWord(std::string_view text, std::string_view word) {
  return std::ranges::equal(text, word, {}, [](char c) {
    return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  });
}

}  // namespace

void IconProbe::note(std::uintptr_t widget, std::string_view text) {
  for (std::size_t i = 0; i < kWords.size(); ++i) {
    if (!sameWord(text, kWords[i])) continue;
    std::lock_guard lock(mutex_);
    if (!labels_[i].done) labels_[i].widget = widget;
  }
}

void IconProbe::tick(std::uint64_t nowMs) {
  for (std::size_t i = 0; i < labels_.size(); ++i) {
    std::uintptr_t w = 0;
    {
      std::lock_guard lock(mutex_);
      Label& l = labels_[i];
      if (l.done || !l.widget) continue;
      if (!l.dueMs) l.dueMs = nowMs + kWaitMs;
      if (nowMs < l.dueMs) continue;
      l.dueMs = 0;
      w = l.widget;
      l.widget = 0;
      l.done = widgets::isText(w, base_) && widgets::isShown(w);
      if (!l.done) continue;
    }
    log_("icon notes for " + std::string(kWords[i]) + ":");
    describeAround(w);
  }
}

void IconProbe::describeAround(std::uintptr_t text) {
  std::uintptr_t top = text;
  for (int i = 0; i < 2; ++i)
    if (const auto p = widgets::parentOf(top)) top = p;
  struct Node {
    std::uintptr_t w;
    int depth;
  };
  std::vector<Node> todo{{top, 0}};
  for (int lines = 0; !todo.empty() && lines < kMaxLines; ++lines) {
    const Node n = todo.back();
    todo.pop_back();
    std::string line(static_cast<std::size_t>(2 + 2 * n.depth), ' ');
    line += widgets::describe(n.w, base_);
    auto kids = widgets::childrenOf(n.w);
    if (!kids.empty()) {
      std::ranges::reverse(kids);
      if (n.depth < 5)
        for (std::uintptr_t c : kids) todo.push_back({c, n.depth + 1});
    } else if (n.w != text && !widgets::isText(n.w, base_)) {
      for (std::uint32_t at : {widget::kFill, widget::kFill + 8}) {
        std::uintptr_t fill = 0;
        std::array<std::uint32_t, 20> raw{};
        if (!readAt(n.w + at, fill) || !fill || !readAt(fill, raw)) continue;
        char b[32];
        std::snprintf(b, sizeof b, " | fill %07X:", widgets::classOf(fill, base_));
        line += b;
        for (std::size_t k = 2; k < raw.size(); ++k) {
          std::snprintf(b, sizeof b, " %X", raw[k]);
          line += b;
        }
      }
    }
    log_(line);
  }
}
