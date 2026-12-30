#include <gtest/gtest.h>

#include "fake_loot.h"

namespace {
constexpr std::uint32_t kPockets = 0xAAA, kBag = 0xBBB;
}

TEST(Loot, AddsUpABagByKind) {
  FakeLoot f;
  const auto pockets = f.add(0, kPockets);
  const auto bag = f.add(pockets, kBag);
  f.add(bag, 1, FakeLoot::kDrugs, 100, 12);
  f.add(bag, 2, FakeLoot::kDrugs, 50, 2);
  f.add(bag, 3, FakeLoot::kJewels, 3000);
  f.add(bag, 4, FakeLoot::kCash, 1, 540);
  f.add(bag, 5);  // not for sale
  LootReader r(f.fns());
  const auto groups = r.read();
  const auto g = LootReader::worth(groups, 1300 + 3000 + 540);
  ASSERT_TRUE(g);
  EXPECT_EQ(g->values, (rows::Values{1300, 3000, 540}));
  EXPECT_EQ(g->items, 4);
  EXPECT_FALSE(LootReader::worth(groups, 4841));
  // Items keep their kind, so the game is asked once for each.
  const int asked = f.classified;
  r.read();
  EXPECT_EQ(f.classified, asked);
}

TEST(Loot, TellsPlacesAndSlotsApart) {
  FakeLoot f;
  const auto pockets = f.add(0, kPockets);
  const auto bag = f.add(0, kBag);
  f.add(pockets, 1, FakeLoot::kDrugs, 10, 1, 7);
  f.add(pockets, 2, FakeLoot::kCash, 1, 25, 8);
  f.add(bag, 3, FakeLoot::kJewels, 400);
  LootReader r(f.fns());
  const auto groups = r.read();
  EXPECT_EQ(LootReader::worth(groups, 400)->container, kBag);
  EXPECT_EQ(LootReader::worth(groups, 35)->container, kPockets);
  EXPECT_EQ(LootReader::worth(groups, 25)->slot, 8u);
  EXPECT_FALSE(LootReader::worth(groups, 435));
}

TEST(Loot, SameWorthButDifferentGoodsIsNoAnswer) {
  FakeLoot f;
  f.add(f.add(0, kPockets), 1, FakeLoot::kDrugs, 10);
  f.add(f.add(0, kBag), 2, FakeLoot::kCash, 1, 10);
  LootReader r(f.fns());
  EXPECT_FALSE(LootReader::worth(r.read(), 10));
}

TEST(Loot, OtherBuyersCountTowardsTheTotalOnly) {
  FakeLoot f;
  const auto bag = f.add(0, kBag);
  f.add(bag, 1, FakeLoot::kDrugs, 10);
  f.add(bag, 2, 0x777, 90);
  LootReader r(f.fns());
  const auto g = LootReader::worth(r.read(), 100);
  ASSERT_TRUE(g);
  EXPECT_EQ(g->values, (rows::Values{10, 0, 0}));
  EXPECT_EQ(g->other, 90);
}

TEST(Loot, WeaponsAreNeverAskedAbout) {
  FakeLoot f;
  const auto bag = f.add(0, kBag);
  LootReader r(f.fns());
  r.read();
  const int before = f.classified;
  f.add(bag, 1, FakeLoot::kDrugs, 10, 1, 0, 0xE68A4A98);
  f.add(bag, 2, FakeLoot::kDrugs, 10, 1, 0, 0x125B4637);
  EXPECT_TRUE(r.read().empty());
  EXPECT_EQ(f.classified, before);
}

TEST(Loot, SaysWhatItCameAcross) {
  FakeLoot f;
  const auto bag = f.add(0, kBag);
  f.add(bag, 1, FakeLoot::kDrugs, 10);
  f.add(bag, 2, FakeLoot::kCash);  // no price
  LootReader r(f.fns());
  EXPECT_EQ(r.summary(), "inventory not available");
  r.read();
  EXPECT_EQ(r.summary(), "inventory: 1 places, 2 items, 2 with a buyer, 1 priced");
}

TEST(Loot, SurvivesMissingAndBrokenData) {
  FakeLoot f;
  const auto bag = f.add(0, kBag);
  f.add(bag, 1, FakeLoot::kDrugs, 10);
  LootReader r(f.fns());
  // Rules not loaded yet: nothing now, everything later.
  const auto config = f.configPtr;
  f.configPtr = 0;
  EXPECT_TRUE(r.read().empty());
  f.configPtr = config;
  EXPECT_EQ(r.read().size(), 1u);
  // No shop named yet: the game's default.
  f.shops[0] = 0;
  EXPECT_EQ(r.read().size(), 1u);
  // Pointers to nowhere, a container inside itself, no price table.
  f.children[bag].push_back(0xDEAD0000);
  f.children[bag].push_back(0);
  std::uintptr_t self = 0;
  std::memcpy(&self, f.inv.data() + inventory::kRoots, 8);
  f.children[bag].push_back(self);
  EXPECT_TRUE(LootReader::worth(r.read(), 10));
  f.pricesPtr = 0x10;
  EXPECT_TRUE(r.read().empty());
  FakeLoot::put(f.inv, inventory::kMap, std::uintptr_t{0});
  EXPECT_TRUE(r.read().empty());
}

// The places as the log of a test in the game listed them: a trunk with two bags in it, the
// bags the player wears, things at home.
TEST(Loot, KnowsTheBagsWornFromThoseInTheTrunk) {
  FakeLoot f;
  const auto player = f.add(0, 0x4F31C2D3);
  const auto worn = f.add(player, carried::kContainer);
  const auto stored = f.add(0, 0x9D966C16);
  const auto trunk = f.add(stored, 0xFD5F2FCB, 0, 0, 1, 0xA772847C);
  const auto home = f.add(stored, 0xB1377CD4, 0, 0, 1, 0x1142580E);
  f.add(home, 1, FakeLoot::kDrugs, 16800);
  f.add(f.add(trunk, 0x0F8B3AA4, 0, 0, 1, 0x2A0DE6F6), 2, FakeLoot::kDrugs, 5100);
  f.add(f.add(trunk, 0x8C703474, 0, 0, 1, 0x42ED18B0), 3, FakeLoot::kJewels, 4800);
  LootReader r(f.fns());
  const auto now = [&] {
    const auto g = LootReader::carried(r.read());
    return g ? g->values : rows::Values{};
  };
  EXPECT_EQ(now(), rows::Values{});
  f.move(trunk, 0, worn);
  EXPECT_EQ(now(), (rows::Values{5100, 0, 0}));  // not the 4,800 left in the trunk
  f.move(trunk, 0, worn);
  EXPECT_EQ(now(), (rows::Values{5100, 4800, 0}));
  f.move(worn, 0, trunk);
  EXPECT_EQ(now(), (rows::Values{0, 4800, 0}));
  f.move(worn, 0, trunk);
  EXPECT_EQ(now(), rows::Values{});
}
