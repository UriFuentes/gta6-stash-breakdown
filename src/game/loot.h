#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/rows.h"

// The game's own functions and data the loot is read with. Plain pointers so tests can stand
// in for them; addresses are absolute.
struct LootFns {
  std::uintptr_t (*playerInventory)();
  std::uintptr_t (*childrenOf)(std::uintptr_t map, const std::uint64_t* id);
  std::uintptr_t (*lootConfig)();
  void (*classify)(std::uintptr_t rules, std::uint16_t count, std::uint32_t* out,
                   std::uintptr_t info, std::uintptr_t transaction);
  std::uintptr_t (*priceFor)(std::uintptr_t list, std::uint16_t count, std::uint32_t shop);
  std::int64_t (*priceValue)(std::uintptr_t record, std::int64_t quantity);
  std::uintptr_t lootConfigOwner = 0;
  std::uintptr_t prices = 0;
  std::uintptr_t shopNarcotics = 0, shopJewelry = 0, shopBills = 0;
};

// What one place in the player's inventory holds.
struct LootGroup {
  std::uint32_t container = 0;  // item name of the container
  std::uint32_t slot = 0;       // 0: everything inside it, else only what sits in this slot
  rows::Values values{};
  std::int64_t other = 0;  // goods for some other buyer
  int items = 0;           // priced items

  std::int64_t total() const { return values[0] + values[1] + values[2] + other; }
};

class LootReader {
 public:
  explicit LootReader(const LootFns& fns) : fns_(fns) {}

  // Every place with something to sell in it. Empty while the inventory cannot be read.
  std::vector<LootGroup> read();

  // What the last read came across, for the log.
  std::string summary() const;

  // The group worth exactly `total` dollars. Several may be, one inside the other: they then
  // hold the same goods. If they do not, there is no telling, and the answer is none.
  static std::optional<LootGroup> worth(const std::vector<LootGroup>& groups, std::int64_t total);

  // What is in the bags the player wears, all of them together, as opposed to in the car's
  // trunk or at home. None if that is nothing.
  static std::optional<LootGroup> carried(const std::vector<LootGroup>& groups);

 private:
  struct Buyer {
    int kind = -1;  // rows::Kind, kKinds = some other buyer, -1 = not for sale
    std::uint32_t shop = 0;
  };
  struct Walk {
    std::uintptr_t map = 0;
    std::vector<LootGroup> groups;
    std::unordered_set<std::uintptr_t> seen;
  };
  LootGroup walk(Walk& w, std::uintptr_t container, int depth);
  Buyer buyerOf(std::uint32_t name, std::uint32_t category, std::uintptr_t info);
  std::int64_t valueOf(std::uint32_t name, const Buyer& buyer, std::int64_t quantity);

  struct Seen {
    bool inventory = false, rules = false, prices = false;
    int roots = 0, items = 0, wanted = 0, priced = 0;
  } last_;

  LootFns fns_;
  std::unordered_map<std::uint32_t, Buyer> buyers_;  // by item name
};
