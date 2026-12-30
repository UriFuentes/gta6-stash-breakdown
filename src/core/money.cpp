#include "core/money.h"

std::optional<std::int64_t> parseMoney(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
  if (s.size() < 2 || s.front() != '$') return std::nullopt;
  s.remove_prefix(1);
  std::int64_t v = 0;
  int digits = 0;
  bool separator = true;  // none before the first digit, and never two in a row
  for (char c : s) {
    if (c >= '0' && c <= '9') {
      if (++digits > 15) return std::nullopt;
      v = v * 10 + (c - '0');
      separator = false;
    } else if (c == ',' && !separator) {
      separator = true;
    } else {
      return std::nullopt;
    }
  }
  if (separator) return std::nullopt;
  return v;
}

std::optional<std::int64_t> parseUiMoney(std::string_view text) {
  std::string plain;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    const char end = c == '<' ? '>' : c == '~' ? '~' : '\0';
    if (end) {
      const std::size_t close = text.find(end, i + 1);
      if (close == std::string_view::npos) return std::nullopt;
      i = close;
    } else if (text.substr(i, 2) == "\xC2\xA0") {
      ++i;
    } else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
      plain += c;
    }
  }
  const std::size_t n = plain.size();
  if (n > 3 && plain[n - 3] == '.' && plain[n - 2] >= '0' && plain[n - 2] <= '9' &&
      plain[n - 1] >= '0' && plain[n - 1] <= '9')
    plain.resize(n - 3);
  return parseMoney(plain);
}

std::string formatMoney(std::int64_t dollars) {
  std::string s = std::to_string(dollars);
  for (int i = static_cast<int>(s.size()) - 3; i > (dollars < 0 ? 1 : 0); i -= 3)
    s.insert(static_cast<std::size_t>(i), ",");
  return "$" + s;
}

float moneyWidth(std::string_view text) {
  constexpr float kGap = 2.4f;  // between characters
  float w = -kGap;
  for (char c : text) w += kGap + (c == ',' ? 8.9f : c == '1' ? 12.0f : c == '$' ? 19.7f : 19.4f);
  return w > 0 ? w : 0;
}
