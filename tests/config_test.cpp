#include <gtest/gtest.h>
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "plugin/config.h"

namespace {
struct TempDir {
  std::filesystem::path dir = std::filesystem::temp_directory_path() /
                              ("sb_cfg_" + std::to_string(GetCurrentProcessId()));
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }
};
}  // namespace

TEST(Config, DefaultsAreTheChosenLook) {
  TempDir t;
  const auto ini = t.dir / "StashBreakdown.ini";
  rows::Settings want;
  want.textPercent = 70;
  want.iconPercent = 75;
  want.gap = 6;
  want.circlePercent = 105;
  want.borderPercent = 100;
  want.circle = want.hideZero = true;
  EXPECT_EQ(loadConfig(ini), want);  // no file yet
  writeDefaultConfig(ini);
  ASSERT_TRUE(std::filesystem::exists(ini));
  EXPECT_EQ(loadConfig(ini), want);
}

TEST(Config, ReadsClampsAndNeverOverwrites) {
  TempDir t;
  const auto ini = t.dir / "StashBreakdown.ini";
  std::filesystem::create_directories(t.dir);
  std::ofstream(ini) << "[StashBreakdown]\nTextSize=80\nIconSize=9999\nBar=0\nOffsetX=-12\nBorder=999\nCircleSize=10\n";
  writeDefaultConfig(ini);
  const auto s = loadConfig(ini);
  EXPECT_EQ(s.textPercent, 80);
  EXPECT_EQ(s.iconPercent, 150);
  EXPECT_TRUE(s.circle);
  EXPECT_EQ(s.offsetX, -12);
  EXPECT_EQ(s.borderPercent, 300);
  EXPECT_EQ(s.circlePercent, 50);
}
