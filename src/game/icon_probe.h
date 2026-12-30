#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

// Writes down, once each, what the game puts next to the words NARCOTICS, JEWELRY and MARKED
// BILLS in its own lists: the class and fill of the icon widgets. The mod draws its icons from
// outlines; these notes are what is needed to use the game's textures instead.
class IconProbe {
 public:
  using LogFn = std::function<void(const std::string&)>;
  IconProbe(std::uintptr_t base, LogFn log) : base_(base), log_(std::move(log)) {}

  void note(std::uintptr_t widget, std::string_view text);  // any thread
  void tick(std::uint64_t nowMs);                           // UI thread

 private:
  struct Label {
    std::uintptr_t widget = 0;
    std::uint64_t dueMs = 0;
    bool done = false;
  };
  void describeAround(std::uintptr_t text);

  std::uintptr_t base_;
  LogFn log_;
  std::mutex mutex_;
  std::array<Label, 3> labels_{};
};
