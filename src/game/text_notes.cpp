#include "game/text_notes.h"

#include <algorithm>
#include <vector>

#include "game/widgets.h"

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

bool looksLikeAnAmount(std::string_view s) {
  if (s.find('$') != std::string_view::npos) return true;
  for (std::size_t i = 1; i + 1 < s.size(); ++i)
    if (s[i] == ',' && digit(s[i - 1]) && digit(s[i + 1])) return true;
  return false;
}

}  // namespace

void TextNotes::note(std::uintptr_t widget, std::string_view text) {
  const bool amount = looksLikeAnAmount(text);
  const bool number = amount || (text.size() <= 12 && std::ranges::any_of(text, digit));
  const std::uint64_t place = number ? widgets::placeOf(widget) : 0;
  std::lock_guard lock(mutex_);
  ++texts_;
  amounts_ += amount;
  if (!number) return;
  const auto end = notes_.begin() + static_cast<std::ptrdiff_t>(count_);
  if (count_ == notes_.size() || std::find_if(notes_.begin(), end, [&](const Note& n) {
                                   return n.place == place;
                                 }) != end)
    return;
  notes_[count_++] = {widget, place, std::string(text), false};
}

void TextNotes::tick(std::uint64_t nowMs) {
  if (nowMs < nextMs_) return;
  nextMs_ = nowMs + 1000;
  std::vector<Note> fresh;
  std::string sum;
  {
    std::lock_guard lock(mutex_);
    for (std::size_t i = 0; i < count_; ++i)
      if (!notes_[i].logged) {
        notes_[i].logged = true;
        fresh.push_back(notes_[i]);
      }
    if (!sumMs_) sumMs_ = nowMs + 15000;
    if (sums_ < 6 && nowMs >= sumMs_) {
      sum = std::to_string(texts_) + " texts set so far, " + std::to_string(amounts_) +
            " that look like an amount";
      sumMs_ = nowMs + (15000ull << ++sums_);
    }
  }
  for (const Note& n : fresh) {
    log_("text \"" + n.text + "\" in " + widgets::chain(n.widget, base_, 12));
  }
  if (!sum.empty()) log_(sum);
}
