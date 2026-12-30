#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <vector>

#include "game/addresses.h"
#include "game/loot.h"

// An inventory laid out in memory like the game's.
struct FakeLoot {
  using Buf = std::vector<std::uint8_t>;
  enum : std::uint32_t { kDrugs = 0xD2799C3B, kJewels = 0x2D7626BA, kCash = 0xC12644A2 };

  Buf inv = Buf(0x200), map = Buf(0x100), owner = Buf(8), config = Buf(0x130), table = Buf(0x80);
  std::deque<Buf> store;
  std::map<std::uint64_t, std::vector<std::uintptr_t>> children;  // by container id
  std::map<std::uint64_t, Buf> lists;
  std::map<std::uintptr_t, std::uint32_t> fence;    // by item info
  std::map<std::uint32_t, std::uint32_t> prices;    // by item name
  std::vector<std::uint8_t> entries;
  std::uintptr_t configPtr = 0, pricesPtr = 0;
  std::uint32_t shops[3]{11, 12, 13};
  int classified = 0;
  std::uint64_t nextId = 1;
  int roots = 0;

  static inline FakeLoot* now = nullptr;

  template <class T>
  static void put(Buf& b, std::size_t at, T v) { std::memcpy(b.data() + at, &v, sizeof v); }
  static std::uintptr_t at(const Buf& b) { return reinterpret_cast<std::uintptr_t>(b.data()); }

  FakeLoot() {
    now = this;
    put(inv, inventory::kMap, at(map));
    configPtr = at(owner);
    put(config, loot_config::kRules, std::uintptr_t{0x1234});
    put(config, loot_config::kRuleCount, std::uint16_t{3});
    pricesPtr = at(table);
  }
  FakeLoot(const FakeLoot&) = delete;

  // A new item inside `parent` (0 = one of the player's own places). Returns its id.
  std::uint64_t add(std::uint64_t parent, std::uint32_t name, std::uint32_t buyer = 0,
                    std::uint32_t price = 0, std::int64_t quantity = 1, std::uint32_t slot = 0,
                    std::uint32_t category = 1) {
    Buf& info = store.emplace_back(0x20);
    put(info, item_info::kName, name);
    put(info, item_info::kCategory, category);
    Buf& it = store.emplace_back(0x48);
    const std::uint64_t id = nextId++;
    put(it, item::kQuantity, quantity);
    put(it, item::kId, id);
    put(it, item::kId + 8, ~id);
    put(it, item::kInfo, at(info));
    put(it, item::kSlot, slot);
    if (buyer) fence[at(info)] = buyer;
    if (price) setPrice(name, price);
    if (parent) children[parent].push_back(at(it));
    else put(inv, inventory::kRoots + 8 * roots++, at(it));
    return id;
  }
  // Moves the item at `index` of one container to the end of another.
  void move(std::uint64_t from, std::size_t index, std::uint64_t to) {
    children[to].push_back(children[from].at(index));
    children[from].erase(children[from].begin() + static_cast<std::ptrdiff_t>(index));
  }
  void setPrice(std::uint32_t name, std::uint32_t price) {
    prices[name] = price;
    entries.assign(prices.size() * prices::kEntrySize, 0);
    std::size_t i = 0;
    for (auto& [n, p] : prices) {
      put(entries, i * prices::kEntrySize, n);
      put(entries, i * prices::kEntrySize + prices::kList, reinterpret_cast<std::uintptr_t>(&p));
      put(entries, i++ * prices::kEntrySize + prices::kListCount, std::uint16_t{1});
    }
    put(table, prices::kItems, at(entries));
    put(table, prices::kItemCount, static_cast<std::uint16_t>(prices.size()));
  }

  LootFns fns() {
    return {[]() { return at(now->inv); },
            [](std::uintptr_t, const std::uint64_t* id) -> std::uintptr_t {
              const auto c = now->children.find(id[0]);
              if (c == now->children.end()) return 0;
              Buf& l = now->lists[id[0]];
              l.assign(0x18, 0);
              put(l, 0x08, reinterpret_cast<std::uintptr_t>(c->second.data()));
              put(l, 0x10, static_cast<std::uint16_t>(c->second.size()));
              return at(l);
            },
            []() { return at(now->config); },
            [](std::uintptr_t, std::uint16_t, std::uint32_t* out, std::uintptr_t info,
               std::uintptr_t) {
              ++now->classified;
              const auto f = now->fence.find(info);
              *out = f == now->fence.end() ? 0 : f->second;
            },
            [](std::uintptr_t list, std::uint16_t, std::uint32_t shop) -> std::uintptr_t {
              return shop ? list : 0;
            },
            [](std::uintptr_t record, std::int64_t n) -> std::int64_t {
              return *reinterpret_cast<std::uint32_t*>(record) * n;
            },
            reinterpret_cast<std::uintptr_t>(&configPtr),
            reinterpret_cast<std::uintptr_t>(&pricesPtr),
            reinterpret_cast<std::uintptr_t>(&shops[0]),
            reinterpret_cast<std::uintptr_t>(&shops[1]),
            reinterpret_cast<std::uintptr_t>(&shops[2])};
  }
};
