#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <utility>
#include <vector>

#include "game/addresses.h"
#include "game/image.h"
#include "test_support.h"

TEST(Image, MatchesOnlyBuild1021) {
  auto h = makePeHeader(1794606036, 0x0B06D000);
  EXPECT_TRUE(imageMatches(h));
  EXPECT_TRUE(imageMatches(makePeHeader(1794606036, 0x0B073000)));  // Darner's darner.exe
  EXPECT_FALSE(imageMatches(makePeHeader(1794606035, 0x0B06D000)));
  EXPECT_TRUE(imageMatches(makePeHeader(1794606036, 0x0B06D000 + 0x00400000)));  // another converted copy
  EXPECT_FALSE(imageMatches(makePeHeader(1794606036, 0x0B06C000)));
  EXPECT_FALSE(imageMatches(makePeHeader(1794606036, 0x0B06D000 + kMaxAddedSections + 0x1000)));
  // ImageBase neither preferred nor the actual base: rejected.
  EXPECT_FALSE(imageMatches(makePeHeader(1794606036, 0x0B06D000, 0x180000000)));
  EXPECT_FALSE(imageMatches(makePeHeader(1794606036, 0x0B06D000, 0x180000000), 0x190000000));
}

TEST(Image, AcceptsRelocatedInMemoryHeader) {
  // The loader rewrites ImageBase to the real base after relocating.
  auto h = makePeHeader(1794606036, 0x0B06D000, 0x7FF600000000);
  EXPECT_TRUE(imageMatches(h, 0x7FF600000000));
  EXPECT_FALSE(imageMatches(h));  // on-disk check has no actual base
}

TEST(Image, RejectsMalformedHeaders) {
  EXPECT_FALSE(imageMatches({}));
  auto h = makePeHeader(1794606036, 0x0B06D000);
  h.resize(0x40);
  EXPECT_FALSE(imageMatches(h));
  auto bad = makePeHeader(1794606036, 0x0B06D000);
  bad[0] = std::byte{'X'};
  EXPECT_FALSE(imageMatches(bad));
}

TEST(Image, EveryByteOfTheCodeCounts) {
  for (const rva::Fn& f : rva::kAll) {
    EXPECT_TRUE(codeMatches(f.bytes, f.bytes));
    for (std::size_t i = 0; i < f.bytes.size(); ++i) {
      rva::Bytes16 live = f.bytes;
      live[i] ^= 0x01;
      EXPECT_FALSE(codeMatches(live, f.bytes)) << std::hex << f.rva << ' ' << i;
    }
    rva::Bytes16 hooked = f.bytes;  // a jump at the entry
    hooked[0] = 0xE9;
    hooked[1] ^= 0x55;
    EXPECT_FALSE(codeMatches(hooked, f.bytes)) << std::hex << f.rva;
  }
}

// What the runners' loaders write over the two heap functions, worked out from their source.
TEST(Image, AllowsTheRunnersThreadStorageChanges) {
  using Code = std::vector<std::uint8_t>;
  const auto with = [](const rva::Fn& f, std::size_t at, const Code& code) {
    rva::Bytes16 live = f.bytes;
    for (std::size_t i = 0; i < code.size() && at + i < live.size(); ++i) live[at + i] = code[i];
    return live;
  };
  const Code call{0xE8, 0x12, 0x34, 0x56, 0x78, 0x0F, 0x1F, 0x40, 0x00};
  const Code zero{0xB8, 0, 0, 0, 0, 0x90};
  for (const auto& [f, at] : {std::pair{rva::kHeapEnter, 7}, std::pair{rva::kHeapLeave, 5}}) {
    // VODKA, Vodka Continued (Legacy), and Larp More Better's plain form.
    EXPECT_TRUE(codeMatches(with(f, at + 6, call), f.bytes));
    // Larp More Better with the index known to be 0.
    auto live = with(f, at, zero);
    EXPECT_TRUE(codeMatches(live, f.bytes));
    for (std::size_t i = 0; at + 6 + i < live.size() && i < call.size(); ++i) live[at + 6 + i] = call[i];
    EXPECT_TRUE(codeMatches(live, f.bytes));
    // Not just anything goes there.
    EXPECT_FALSE(codeMatches(with(f, at, {0x90, 0x90}), f.bytes));
    EXPECT_FALSE(codeMatches(with(f, at, {0xB8, 1, 0, 0, 0, 0x90}), f.bytes));
    EXPECT_FALSE(codeMatches(with(f, at + 6, {0xE9}), f.bytes));
    EXPECT_FALSE(codeMatches(with(f, 0, {0xEB, 0x1A}), f.bytes));
  }
  // Larp More Better 0.9.1 by default: the first check skipped, and the second one's load moved up.
  EXPECT_TRUE(codeMatches(with(rva::kHeapEnter, 7, {0xEB, 0x1A, 0x66, 0x0F, 0x1F, 0x84, 0, 0, 0}),
                          rva::kHeapEnter.bytes));
  EXPECT_TRUE(codeMatches(with(rva::kHeapLeave, 5, {0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0x48, 0x8B}),
                          rva::kHeapLeave.bytes));
}

TEST(Image, FindTitleImageReturnsNothingOnHost) {
  EXPECT_FALSE(findTitleImage(std::chrono::milliseconds(0)).has_value());
}

TEST(Image, RealGameExeHeadersMatch) {
  int seen = 0;
  for (const char* p : {R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)",
                        R"(C:\GTAVI\Grand Theft Auto VI\game\native\darner.exe)"}) {
    std::ifstream f(std::filesystem::path(p), std::ios::binary);
    if (!f) continue;
    std::vector<std::byte> hdr(0x400);
    f.read(reinterpret_cast<char*>(hdr.data()), hdr.size());
    ASSERT_EQ(static_cast<std::size_t>(f.gcount()), hdr.size());
    EXPECT_TRUE(imageMatches(hdr)) << p;
    ++seen;
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
}

namespace {
// Reserves a region and (optionally) writes a header whose ImageBase is the
// region's own address, like a relocated image.
struct Region {
  std::uint8_t* p;
  explicit Region(std::size_t size = 0x2000) {
    p = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
  }
  ~Region() { VirtualFree(p, 0, MEM_RELEASE); }
  void writeHeader(std::size_t off, std::uint32_t stamp) {
    auto h = makePeHeader(stamp, 0x0B06D000, reinterpret_cast<std::uint64_t>(p + off));
    std::memcpy(p + off, h.data(), h.size());
  }
};
constexpr auto kShort = std::chrono::milliseconds(0);
}  // namespace

TEST(Image, FindsMatchingRegion) {
  Region r;
  r.writeHeader(0, 1794606036);
  auto found = findTitleImage(kShort);
  ASSERT_TRUE(found.has_value());
  EXPECT_EQ(found->base, reinterpret_cast<std::uintptr_t>(r.p));
  EXPECT_EQ(found->size, 0x0B06D000u);
}

TEST(Image, SkipsRegionWithoutHeaderOrWrongStamp) {
  Region none;
  EXPECT_FALSE(findTitleImage(kShort).has_value());
  Region wrong;
  wrong.writeHeader(0, 1794606035);
  EXPECT_FALSE(findTitleImage(kShort).has_value());
}

TEST(Image, SkipsUnreadableRegion) {
  Region r;
  r.writeHeader(0, 1794606036);
  DWORD old;
  ASSERT_TRUE(VirtualProtect(r.p, 0x1000, PAGE_NOACCESS, &old));
  EXPECT_FALSE(findTitleImage(kShort).has_value());
}

TEST(Image, SkipsHeaderNotAtAllocationBase) {
  Region r;  // two pages; header on page 2, page 1 split off by protection
  r.writeHeader(0x1000, 1794606036);
  DWORD old;
  ASSERT_TRUE(VirtualProtect(r.p, 0x1000, PAGE_READONLY, &old));
  EXPECT_FALSE(findTitleImage(kShort).has_value());
}
