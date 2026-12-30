#pragma once
#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>
#include <vector>

// Remembers which text widgets last showed a plain money amount. Any thread.
class MoneyTexts {
 public:
  struct Entry {
    std::uintptr_t widget = 0;
    std::int64_t amount = 0;
    std::uint64_t changes = 0;  // grows with every new amount anywhere
  };

  // Called for every text the game sets.
  void note(std::uintptr_t widget, std::string_view text);
  std::optional<Entry> find(std::uintptr_t widget) const;
  std::vector<Entry> all() const;  // latest change first
  std::uint64_t changes() const;   // new amounts seen so far
  void forget(std::uintptr_t widget);

 private:
  mutable std::mutex mutex_;
  std::array<Entry, 256> entries_{};
  std::uint64_t changes_ = 0;
};
