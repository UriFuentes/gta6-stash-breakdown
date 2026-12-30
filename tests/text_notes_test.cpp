#include <gtest/gtest.h>

#include <vector>

#include "game/text_notes.h"

TEST(TextNotes, LogsAmountsOnceEachAndCounts) {
  std::vector<std::string> log;
  TextNotes n(0x7000000000, [&](const std::string& s) { log.push_back(s); });
  std::vector<std::uint8_t> a(0x200), b(0x200);
  const auto wa = reinterpret_cast<std::uintptr_t>(a.data()), wb = reinterpret_cast<std::uintptr_t>(b.data());
  b[0x134] = 1;  // another name
  n.note(wa, "~g~$4,740");
  n.note(wa, "$5,000");
  n.note(wb, "4,740");
  n.note(wb, "hello, world 3");
  n.tick(1000);
  ASSERT_EQ(log.size(), 2u);
  EXPECT_NE(log[0].find("text \"~g~$4,740\" in"), std::string::npos);
  n.tick(3000);
  EXPECT_EQ(log.size(), 2u);
  n.tick(17000);
  ASSERT_EQ(log.size(), 3u);
  EXPECT_EQ(log[2], "4 texts set so far, 3 that look like an amount");
  for (int i = 0; i < 2000; ++i) n.tick(18000 + i * 1000ull);
  EXPECT_EQ(log.size(), 8u);  // a handful of times, then silence
}
