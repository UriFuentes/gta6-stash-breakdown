#include "plugin/config.h"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <system_error>

void writeDefaultConfig(const std::filesystem::path& ini) {
  std::error_code ec;
  if (std::filesystem::exists(ini, ec) || ec) return;
  std::filesystem::create_directories(ini.parent_path(), ec);
  std::ofstream f(ini, std::ios::binary);
  f << "; Stash Breakdown. Saving this file changes the rows while you play.\r\n"
       "[StashBreakdown]\r\n"
       "; Percent of the total's text (20 to 150).\r\n"
       "TextSize=70\r\n"
       "; Percent of the bag icon (20 to 150).\r\n"
       "IconSize=75\r\n"
       "; Percent of the dark circle's usual size around the icon (50 to 200).\r\n"
       "CircleSize=105\r\n"
       "; Percent of the black border around the game's own numbers (0 to 300).\r\n"
       "Border=100\r\n"
       "; Space between rows (0 to 60). The total's digits are 27 high.\r\n"
       "RowGap=6\r\n"
       "; 1 = on, 0 = off.\r\n"
       "Circle=1\r\n"
       "HideZeroRows=1\r\n"
       "; Move the rows right and down (-600 to 600, in the same units as RowGap).\r\n"
       "OffsetX=0\r\n"
       "OffsetY=0\r\n";
}

rows::Settings loadConfig(const std::filesystem::path& ini) {
  auto get = [&](const wchar_t* key, int fallback, int lo, int hi) {
    const int v = static_cast<int>(
        GetPrivateProfileIntW(L"StashBreakdown", key, fallback, ini.c_str()));
    return std::clamp(v, lo, hi);
  };
  rows::Settings s;
  s.textPercent = get(L"TextSize", s.textPercent, 20, 150);
  s.iconPercent = get(L"IconSize", s.iconPercent, 20, 150);
  s.circlePercent = get(L"CircleSize", s.circlePercent, 50, 200);
  s.borderPercent = get(L"Border", s.borderPercent, 0, 300);
  s.gap = static_cast<float>(get(L"RowGap", static_cast<int>(s.gap), 0, 60));
  s.circle = get(L"Circle", 1, 0, 1) != 0;
  s.hideZero = get(L"HideZeroRows", 1, 0, 1) != 0;
  s.offsetX = static_cast<float>(get(L"OffsetX", 0, -600, 600));
  s.offsetY = static_cast<float>(get(L"OffsetY", 0, -600, 600));
  return s;
}
