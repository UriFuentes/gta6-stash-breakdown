#include "game/loot.h"

#include <algorithm>
#include <array>
#include <cstdio>

#include "game/addresses.h"
#include "game/guarded.h"
#include "game/safe_mem.h"

namespace {

// Names the game's buyer rules answer with.
constexpr std::uint32_t kFenceDrugs = 0xD2799C3B;
constexpr std::uint32_t kFenceJewelry = 0x2D7626BA;
constexpr std::uint32_t kFenceCash = 0xC12644A2;
// The shop the game falls back to while scripts have not named one.
constexpr std::uint32_t kDefaultShop = 0x30AA1CF3;
// Weapons and their parts: never loot, and their rules look things up elsewhere.
constexpr std::uint32_t kWeapons = 0xE68A4A98, kWeaponParts = 0x125B4637;

constexpr int kMaxDepth = 8;
constexpr std::size_t kMaxItems = 6000;

void add(LootGroup& to, const LootGroup& from) {
  for (int k = 0; k < rows::kKinds; ++k) to.values[k] += from.values[k];
  to.other += from.other;
  to.items += from.items;
}

std::uint32_t nameOf(std::uintptr_t itemPtr) {
  std::uintptr_t info = 0;
  std::uint32_t name = 0;
  if (readAt(itemPtr + item::kInfo, info) && info) readAt(info + item_info::kName, name);
  return name;
}

}  // namespace

std::vector<LootGroup> LootReader::read() {
  Walk w;
  last_ = {};
  std::uintptr_t inv = 0;
  if (!guardedCall(inv, fns_.playerInventory) || !inv ||
      !readAt(inv + inventory::kMap, w.map) || !w.map)
    return {};
  last_.inventory = true;
  std::array<std::uintptr_t, inventory::kRootCount + 1> roots{};
  for (std::uint32_t i = 0; i < inventory::kRootCount; ++i)
    readAt(inv + inventory::kRoots + i * 8ull, roots[i]);
  readAt(w.map + inventory::kMapRoot, roots.back());
  for (std::uintptr_t r : roots)
    if (r && w.seen.insert(r).second) ++last_.roots, walk(w, r, 0);
  return std::move(w.groups);
}

LootGroup LootReader::walk(Walk& w, std::uintptr_t container, int depth) {
  LootGroup all{.container = nameOf(container)};
  std::array<std::uint64_t, 2> id{};
  std::uintptr_t list = 0, items = 0;
  std::uint16_t count = 0;
  if (depth >= kMaxDepth || !readAt(container + item::kId, id) || !id[0] || !id[1] ||
      !guardedCall(list, fns_.childrenOf, w.map, id.data()) || !list ||
      !readAt(list + 0x08, items) || !readAt(list + 0x10, count))
    return all;

  std::vector<LootGroup> slots;
  for (std::uint16_t i = 0; i < count && w.seen.size() < kMaxItems; ++i) {
    std::uintptr_t it = 0, info = 0;
    std::int64_t quantity = 0;
    std::uint32_t name = 0, category = 0, slot = 0;
    if (!readAt(items + i * 8ull, it) || !it || !w.seen.insert(it).second) continue;
    ++last_.items;
    LootGroup one;
    if (readAt(it + item::kQuantity, quantity) && quantity > 0 && readAt(it + item::kInfo, info) &&
        info && readAt(info + item_info::kName, name) &&
        readAt(info + item_info::kCategory, category)) {
      const Buyer b = buyerOf(name, category, info);
      const std::int64_t value = b.kind < 0 ? 0 : valueOf(name, b, quantity);
      last_.wanted += b.kind >= 0;
      if (value > 0) {
        ++last_.priced;
        (b.kind < rows::kKinds ? one.values[b.kind] : one.other) = value;
        one.items = 1;
      }
    }
    add(one, walk(w, it, depth + 1));
    if (!one.items) continue;
    add(all, one);
    if (!readAt(it + item::kSlot, slot) || !slot) continue;
    auto s = std::ranges::find(slots, slot, &LootGroup::slot);
    if (s == slots.end())
      s = slots.insert(slots.end(), LootGroup{.container = all.container, .slot = slot});
    add(*s, one);
  }
  if (all.items) w.groups.push_back(all);
  if (slots.size() > 1) w.groups.insert(w.groups.end(), slots.begin(), slots.end());
  return all;
}

LootReader::Buyer LootReader::buyerOf(std::uint32_t name, std::uint32_t category,
                                      std::uintptr_t info) {
  if (category == kWeapons || category == kWeaponParts) return {};
  if (const auto it = buyers_.find(name); it != buyers_.end()) return it->second;
  std::uintptr_t owner = 0, config = 0, rules = 0;
  std::uint16_t count = 0;
  if (!readAt(fns_.lootConfigOwner, owner) || !owner || !guardedCall(config, fns_.lootConfig) ||
      !config || !readAt(config + loot_config::kRules, rules) || !rules ||
      !readAt(config + loot_config::kRuleCount, count) || !count)
    return {};  // not loaded yet: ask again next time
  last_.rules = true;

  std::uint32_t answer = 0;
  if (!guardedRun(fns_.classify, rules, count, &answer, info, std::uintptr_t{0})) return {};
  Buyer b;
  if (answer == kFenceDrugs) b.kind = rows::kNarcotics;
  else if (answer == kFenceJewelry) b.kind = rows::kJewelry;
  else if (answer == kFenceCash) b.kind = rows::kMarkedBills;
  else if (answer) b = {rows::kKinds, answer};
  buyers_.emplace(name, b);
  return b;
}

std::int64_t LootReader::valueOf(std::uint32_t name, const Buyer& buyer, std::int64_t quantity) {
  std::uint32_t shop = buyer.shop;
  if (buyer.kind < rows::kKinds) {
    const std::uintptr_t at[]{fns_.shopNarcotics, fns_.shopJewelry, fns_.shopBills};
    if (!readAt(at[buyer.kind], shop) || !shop) shop = kDefaultShop;
  }
  std::uintptr_t table = 0, entries = 0, list = 0, record = 0;
  std::uint16_t count = 0, listCount = 0;
  if (!readAt(fns_.prices, table) || !table || !readAt(table + prices::kItems, entries) ||
      !entries || !readAt(table + prices::kItemCount, count))
    return 0;
  last_.prices = count > 0;
  std::uint32_t lo = 0, hi = count;
  while (lo < hi) {
    const std::uint32_t mid = (lo + hi) / 2;
    std::uint32_t key = 0;
    if (!readAt(entries + mid * std::uint64_t{prices::kEntrySize}, key)) return 0;
    if (key < name) lo = mid + 1;
    else hi = mid;
  }
  const std::uintptr_t entry = entries + lo * std::uint64_t{prices::kEntrySize};
  std::uint32_t key = 0;
  std::int64_t value = 0;
  if (lo == count || !readAt(entry, key) || key != name || !readAt(entry + prices::kList, list) ||
      !readAt(entry + prices::kListCount, listCount) || !list ||
      !guardedCall(record, fns_.priceFor, list, listCount, shop) || !record ||
      !guardedCall(value, fns_.priceValue, record, quantity))
    return 0;
  return value;
}

std::string LootReader::summary() const {
  if (!last_.inventory) return "inventory not available";
  char b[200];
  std::snprintf(b, sizeof b, "inventory: %d places, %d items, %d with a buyer, %d priced%s%s",
                last_.roots, last_.items, last_.wanted, last_.priced,
                last_.rules || !buyers_.empty() ? "" : "; buyer rules not loaded",
                last_.prices || !last_.wanted ? "" : "; no price table");
  return b;
}

std::optional<LootGroup> LootReader::worth(const std::vector<LootGroup>& groups,
                                           std::int64_t total) {
  std::optional<LootGroup> found;
  for (const LootGroup& g : groups) {
    if (g.total() != total) continue;
    if (found && found->values != g.values) return std::nullopt;
    if (!found) found = g;
  }
  return found;
}

std::optional<LootGroup> LootReader::carried(const std::vector<LootGroup>& groups) {
  // The first: the player's own things are read before those kept elsewhere.
  for (const LootGroup& g : groups)
    if (g.container == ::carried::kContainer && !g.slot) return g;
  return std::nullopt;
}
