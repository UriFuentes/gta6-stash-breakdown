#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <vector>

#include "game/addresses.h"
#include "game/vodka_owned.h"

// Every function the mod hooks or calls holds the expected code in both game executables.
TEST(Addresses, MatchTheInstalledGame) {
  int seen = 0;
  for (const char* path : {R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)",
                           R"(C:\GTAVI\Grand Theft Auto VI\game\native\darner.exe)"}) {
    std::ifstream f(path, std::ios::binary);
    if (!f) continue;
    ++seen;
    std::vector<char> h(0x1000);
    f.read(h.data(), h.size());
    auto u32 = [&](std::size_t o) { std::uint32_t v; std::memcpy(&v, &h[o], 4); return v; };
    auto u16 = [&](std::size_t o) { std::uint16_t v; std::memcpy(&v, &h[o], 2); return v; };
    const std::size_t pe = u32(0x3C), sec = pe + 24 + u16(pe + 20);
    for (const rva::Fn& fn : rva::kAll) {
      bool found = false;
      for (int i = 0; i < u16(pe + 6); ++i) {
        const std::uint32_t va = u32(sec + 40 * i + 12), raw = u32(sec + 40 * i + 16),
                            off = u32(sec + 40 * i + 20);
        if (fn.rva < va || fn.rva >= va + raw) continue;
        rva::Bytes16 got{};
        f.seekg(static_cast<std::streamoff>(off) + fn.rva - va);
        f.read(reinterpret_cast<char*>(got.data()), got.size());
        EXPECT_EQ(got, fn.bytes) << path << " rva " << std::hex << fn.rva;
        found = true;
      }
      EXPECT_TRUE(found) << std::hex << fn.rva;
    }
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
}

TEST(Addresses, TheTickEntryPointsAtTheMinimapUpdate) {
  int seen = 0;
  for (const char* path : {R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)",
                           R"(C:\GTAVI\Grand Theft Auto VI\game\native\darner.exe)"}) {
  std::ifstream f(path, std::ios::binary);
  if (!f) continue;
  ++seen;
  std::vector<char> h(0x1000);
  f.read(h.data(), h.size());
  auto u32 = [&](std::size_t o) { std::uint32_t v; std::memcpy(&v, &h[o], 4); return v; };
  auto u16 = [&](std::size_t o) { std::uint16_t v; std::memcpy(&v, &h[o], 2); return v; };
  const std::size_t pe = u32(0x3C), sec = pe + 24 + u16(pe + 20);
  std::uint64_t got = 0;
  for (int i = 0; i < u16(pe + 6); ++i) {
    const std::uint32_t va = u32(sec + 40 * i + 12), raw = u32(sec + 40 * i + 16);
    if (rva::kMinimapTickEntry < va || rva::kMinimapTickEntry >= va + raw) continue;
    f.seekg(static_cast<std::streamoff>(u32(sec + 40 * i + 20)) + rva::kMinimapTickEntry - va);
    f.read(reinterpret_cast<char*>(&got), 8);
  }
  EXPECT_EQ(got, 0x140000000ull + rva::kMinimapTick) << path;
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
}

TEST(Addresses, TheHookAvoidsOtherOwners) {
  // Every function WardrobeNames, MoreOutfits and Speedometer hook: all may be installed.
  constexpr std::uint32_t kOthers[]{0x037580D0, 0x03E87B60, 0x03E87B00, 0x03E915E0, 0x03E91590,
                                    0x03E848E0, 0x0583F9B0, 0x03DE2550, 0x00B853B0, 0x02882F40,
                                    0x028851C0, 0x01C36490, 0x027C4E70, 0x00B83EC0, 0x00B84870};
  for (const auto rva : {rva::kSetText.rva, rva::kLabelText.rva, rva::kDestroyText.rva}) {
    EXPECT_EQ(std::ranges::find(kOthers, rva), std::end(kOthers));
    EXPECT_EQ(std::ranges::find(kVodkaOwnedRvas, rva), kVodkaOwnedRvas.end());
  }
}

// The rows are added to a layer as if it were a panel: it must lay out and take in children the
// same way.
TEST(Addresses, ALayerTreatsItsChildrenLikeAPanel) {
  int seen = 0;
  for (const char* path : {R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)",
                           R"(C:\GTAVI\Grand Theft Auto VI\game\native\darner.exe)"}) {
    std::ifstream f(path, std::ios::binary);
    if (!f) continue;
    ++seen;
    std::vector<char> h(0x1000);
    f.read(h.data(), h.size());
    auto u32 = [&](std::size_t o) { std::uint32_t v; std::memcpy(&v, &h[o], 4); return v; };
    auto u16 = [&](std::size_t o) { std::uint16_t v; std::memcpy(&v, &h[o], 2); return v; };
    const std::size_t pe = u32(0x3C), sec = pe + 24 + u16(pe + 20);
    auto entry = [&](std::uint32_t table, int slot) {
      const std::uint32_t at = table + 8 * slot;
      std::uint64_t got = 0;
      for (int i = 0; i < u16(pe + 6); ++i) {
        const std::uint32_t va = u32(sec + 40 * i + 12), raw = u32(sec + 40 * i + 16);
        if (at < va || at >= va + raw) continue;
        f.seekg(static_cast<std::streamoff>(u32(sec + 40 * i + 20)) + at - va);
        f.read(reinterpret_cast<char*>(&got), 8);
      }
      return got;
    };
    for (const int slot : {34, 35, 36, 37, 38, 39, 40, 46, 47, 48, 50, 51, 52, 94}) {
      EXPECT_NE(entry(rva::kPanelVtable, slot), 0u);
      EXPECT_EQ(entry(rva::kLayerVtable, slot), entry(rva::kPanelVtable, slot)) << path << " " << slot;
    }
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
}
