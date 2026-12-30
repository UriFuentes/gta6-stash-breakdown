#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

// Writes down, once per place in the UI, the texts that look like a number and where they
// sit; and now and then how many texts were seen. For finding out why a counter is missed.
class TextNotes {
 public:
  using LogFn = std::function<void(const std::string&)>;
  TextNotes(std::uintptr_t base, LogFn log) : base_(base), log_(std::move(log)) {}

  void note(std::uintptr_t widget, std::string_view text);  // any thread
  void tick(std::uint64_t nowMs);                           // UI thread

 private:
  struct Note {
    std::uintptr_t widget = 0;
    std::uint64_t place = 0;
    std::string text;
    bool logged = false;
  };
  std::uintptr_t base_;
  LogFn log_;
  std::mutex mutex_;
  std::array<Note, 120> notes_{};
  std::size_t count_ = 0;
  std::uint64_t texts_ = 0, amounts_ = 0;
  std::uint64_t nextMs_ = 0, sumMs_ = 0;
  int sums_ = 0;
};
