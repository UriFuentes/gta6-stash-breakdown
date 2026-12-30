#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// "$4,740" -> 4740. The text must hold exactly one dollar amount; words, markup or a second
// amount around it make it something other than a money counter.
std::optional<std::int64_t> parseMoney(std::string_view text);

// The same for a text as the UI gets it: markup (<...>, ~...~), spaces around the amount and
// cents are allowed.
std::optional<std::int64_t> parseUiMoney(std::string_view text);

// 4740 -> "$4,740", the way the HUD writes it.
std::string formatMoney(std::int64_t dollars);

// Width of a money text on the mockup's scale, where the total's capitals are kTotalCap high.
float moneyWidth(std::string_view text);
