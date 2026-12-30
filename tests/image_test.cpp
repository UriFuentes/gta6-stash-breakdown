#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstring>

#include "game/image.h"
#include "test_support.h"

TEST(Image, MatchesOnlyBuild1021) {
  auto h = makePeHeader(1794606036, 0x0B06D000);
  EXPECT_TRUE(imageMatches(h));
  EXPECT_TRUE(imageMatches(makePeHeader(1794606036, 0x0B073000)));  // Darner's darner.exe
  EXPECT_FALSE(imageMatches(makePeHeader(1794606035, 0x0B06D000)));
  EXPECT_FALSE(imageMatches(makePeHeader(1794606036, 0x0B06C000)));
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
