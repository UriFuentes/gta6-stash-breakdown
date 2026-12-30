#include "game/money_texts.h"

#include <algorithm>
#include <functional>
#include <iterator>

#include "core/money.h"

void MoneyTexts::note(std::uintptr_t widget, std::string_view text) {
  const auto amount = parseUiMoney(text);
  std::lock_guard lock(mutex_);
  auto it = std::ranges::find(entries_, widget, &Entry::widget);
  if (!amount) {
    if (it != entries_.end()) *it = {};
    return;
  }
  if (it == entries_.end()) it = std::ranges::min_element(entries_, {}, &Entry::changes);
  else if (it->amount == *amount) return;
  *it = {widget, *amount, ++changes_};
}

std::optional<MoneyTexts::Entry> MoneyTexts::find(std::uintptr_t widget) const {
  std::lock_guard lock(mutex_);
  const auto it = std::ranges::find(entries_, widget, &Entry::widget);
  if (!widget || it == entries_.end()) return std::nullopt;
  return *it;
}

std::vector<MoneyTexts::Entry> MoneyTexts::all() const {
  std::vector<Entry> v;
  {
    std::lock_guard lock(mutex_);
    std::ranges::copy_if(entries_, std::back_inserter(v), [](const Entry& e) { return e.widget != 0; });
  }
  std::ranges::sort(v, std::greater{}, &Entry::changes);
  return v;
}

std::uint64_t MoneyTexts::changes() const {
  std::lock_guard lock(mutex_);
  return changes_;
}

void MoneyTexts::forget(std::uintptr_t widget) {
  std::lock_guard lock(mutex_);
  if (const auto it = std::ranges::find(entries_, widget, &Entry::widget); it != entries_.end())
    *it = {};
}
