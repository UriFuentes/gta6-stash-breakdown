#pragma once
#include <cstdint>
#include <functional>
#include <set>
#include <string>

#include "game/money_texts.h"

// Reads the texts that are on screen straight from the widget tree the minimap is in, so that
// a counter is found however the game filled it. Writes each kind of number and progress ring
// down once, with where it sits. UI thread only.
class HudScan {
 public:
  using LogFn = std::function<void(const std::string&)>;
  using TextFn = std::function<std::string(std::uintptr_t widget)>;
  HudScan(std::uintptr_t base, MoneyTexts& texts, TextFn textOf, LogFn log)
      : base_(base), texts_(texts), textOf_(std::move(textOf)), log_(std::move(log)) {}

  // `inside` is any widget of the tree.
  void tick(std::uintptr_t inside, std::uint64_t nowMs);

  // The ring of the stash bag's row, if the last look found it on screen.
  std::uintptr_t bagRing() const { return bagRing_; }

 private:
  std::uintptr_t base_;
  MoneyTexts& texts_;
  TextFn textOf_;
  LogFn log_;
  std::set<std::uint64_t> seen_;
  std::uint64_t nextMs_ = 0;
  std::uintptr_t bagRing_ = 0;
  bool saidSize_ = false;
};
