#include <gtest/gtest.h>

#include <cstring>
#include <deque>
#include <vector>

#include "game/addresses.h"
#include "game/hud_scan.h"
#include "game/safe_mem.h"

namespace {

constexpr std::uintptr_t kBase = 0x7000000000;

struct Tree {
  std::deque<std::vector<std::uint8_t>> memory;
  std::deque<std::vector<std::uintptr_t>> lists;
  std::uintptr_t add(std::uint32_t cls, std::uint32_t name, std::uintptr_t parent) {
    const auto w = reinterpret_cast<std::uintptr_t>(memory.emplace_back(0x200).data());
    writeAt(w, kBase + cls);
    writeAt(w + widget::kNameHash, name);
    writeAt(w + widget::kShown, std::uint8_t{1});
    if (!parent) return w;
    writeAt(w + widget::kParent, parent);
    std::uint32_t n = 0;
    readAt(parent + widget::kChildCount, n);
    std::uintptr_t old = 0;
    readAt(parent + widget::kChildren, old);
    auto& l = lists.emplace_back(n + 1);
    if (n) std::memcpy(l.data(), reinterpret_cast<void*>(old), n * 8ull);
    l[n] = w;
    writeAt(parent + widget::kChildren, reinterpret_cast<std::uintptr_t>(l.data()));
    writeAt(parent + widget::kChildCount, n + 1);
    return w;
  }
};

}  // namespace

TEST(HudScan, FindsWhatIsOnScreenAndLogsItOnce) {
  Tree t;
  const auto root = t.add(rva::kPanelVtable, 1, 0), map = t.add(rva::kPanelVtable, 2, root),
             minimap = t.add(rva::kPanelVtable, 3, map), bag = t.add(rva::kPanelVtable, 4, root),
             hidden = t.add(rva::kPanelVtable, 5, root);
  t.add(rva::kRingVtable, 6, bag);
  const auto total = t.add(rva::kTextVtable, 7, bag), old = t.add(rva::kTextVtable, 8, hidden),
             word = t.add(rva::kTextVtable, 9, bag);
  writeAt(hidden + widget::kShown, std::uint8_t{0});
  MoneyTexts texts;
  std::vector<std::string> log;
  std::string shows = "$4,740";
  HudScan scan(kBase, texts, [&](std::uintptr_t w) { return w == word ? "PARK" : shows; },
               [&](const std::string& s) { log.push_back(s); });
  scan.tick(minimap, 5000);
  ASSERT_TRUE(texts.find(total));
  EXPECT_EQ(texts.find(total)->amount, 4740);
  EXPECT_FALSE(texts.find(old));
  ASSERT_EQ(log.size(), 3u);  // the ring, the total, the size
  EXPECT_NE(log[0].find("ring in 619D220/00000006"), std::string::npos);
  EXPECT_NE(log[1].find("\"$4,740\" in 61A2C90/00000007"), std::string::npos);
  shows = "$5,000";
  scan.tick(minimap, 5500);  // too soon
  EXPECT_EQ(texts.find(total)->amount, 4740);
  scan.tick(minimap, 6100);
  EXPECT_EQ(texts.find(total)->amount, 5000);
  EXPECT_EQ(log.size(), 3u);
}

TEST(HudScan, FindsTheRingOfTheBagsRowAndNoOther) {
  Tree t;
  const auto root = t.add(rva::kPanelVtable, 1, 0), column = t.add(rva::kPanelVtable, 2, root);
  auto row = [&](std::uint32_t a, std::uint32_t b) {
    const auto outer = t.add(rva::kPanelVtable, b, column), inner = t.add(rva::kPanelVtable, a, outer),
               icon = t.add(rva::kPanelVtable, hud::kBagRing[1], inner);
    return t.add(rva::kRingVtable, hud::kBagRing[0], icon);
  };
  row(0x6283007D, 0xF8B9FAD9);  // cash
  MoneyTexts texts;
  HudScan scan(kBase, texts, [](std::uintptr_t) { return ""; }, [](const std::string&) {});
  scan.tick(column, 5000);
  EXPECT_EQ(scan.bagRing(), 0u);
  const auto ring = row(hud::kBagRing[2], hud::kBagRing[3]);
  scan.tick(column, 6000);
  EXPECT_EQ(scan.bagRing(), ring);
  writeAt(ring + widget::kShown, std::uint8_t{0});
  scan.tick(column, 7000);
  EXPECT_EQ(scan.bagRing(), 0u);
}
