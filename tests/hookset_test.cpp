#include <gtest/gtest.h>

#include <array>

#include "game/hookset.h"
#include "test_support.h"

TEST(HookSet, AllOrNothing) {  // one bad prologue -> nothing installed
  FakeImage img;
  img.put(0x1000, {0x48, 0x89, 0x5C});
  img.put(0x2000, {0x90, 0x90, 0x90});
  HookSet hs;
  int a{}, b{};
  std::array specs{spec(0x1000, {0x48, 0x89, 0x5C}, &a), spec(0x2000, {0x48, 0x89, 0x5C}, &b)};
  EXPECT_FALSE(hs.install(img.base(), FakeImage::kSize, specs));
  EXPECT_EQ(img.bytes(0x1000, 3), (std::vector<uint8_t>{0x48, 0x89, 0x5C}));
  EXPECT_EQ(img.bytes(0x2000, 3), (std::vector<uint8_t>{0x90, 0x90, 0x90}));
}

TEST(HookSet, RefusesVodkaOwnedRva) {
  FakeImage img;
  HookSet hs;
  int a{};
  // The owned RVA is rejected before any memory is read, so a huge rva is safe.
  std::array specs{spec(0x022BF310, {0x56, 0x57}, &a)};
  EXPECT_FALSE(hs.install(img.base(), FakeImage::kSize, specs));
}

namespace {
int detourFn() { return 2; }
using Fn = int (*)();
Fn gOriginal = nullptr;
}  // namespace

TEST(HookSet, InstallsAndRemovesWhenAllProloguesMatch) {
  FakeImage img;
  // mov [rsp+8], rbx ; mov eax, 1 ; ret
  const std::vector<std::uint8_t> code{0x48, 0x89, 0x5C, 0x24, 0x08, 0xB8, 1, 0, 0, 0, 0xC3};
  img.put(0x1000, code);
  auto fn = reinterpret_cast<Fn>(img.base() + 0x1000);
  ASSERT_EQ(fn(), 1);

  HookSet hs;
  std::array specs{spec(0x1000, {0x48, 0x89, 0x5C, 0x24, 0x08},
                        reinterpret_cast<void*>(&detourFn),
                        reinterpret_cast<void**>(&gOriginal))};
  ASSERT_TRUE(hs.install(img.base(), FakeImage::kSize, specs));
  EXPECT_EQ(fn(), 2);
  ASSERT_NE(gOriginal, nullptr);
  EXPECT_EQ(gOriginal(), 1);
  hs.removeAll();
  EXPECT_EQ(img.bytes(0x1000, code.size()), code);
  EXPECT_EQ(fn(), 1);
}

TEST(HookSet, RefusesOutOfRangeRva) {
  FakeImage img;
  HookSet hs;
  int a{};
  std::array past{spec(0x1000000, {0x48, 0x89, 0x5C, 0x24, 0x08}, &a)};
  EXPECT_FALSE(hs.install(img.base(), FakeImage::kSize, past));
  std::array straddle{spec(FakeImage::kSize - 2, {0x48, 0x89, 0x5C, 0x24, 0x08}, &a)};
  EXPECT_FALSE(hs.install(img.base(), FakeImage::kSize, straddle));
}

TEST(HookSet, Phase2FailureRollsBackAndAllowsFreshInstall) {
  FakeImage img;
  const std::vector<std::uint8_t> code{0x48, 0x89, 0x5C, 0x24, 0x08, 0xB8, 1, 0, 0, 0, 0xC3};
  img.put(0x1000, code);
  const std::vector<std::uint8_t> pro{0x48, 0x89, 0x5C, 0x24, 0x08};
  HookSet hs;
  // Same RVA twice: both pass Phase 1, the second MH_CreateHook fails.
  std::array dup{spec(0x1000, pro, reinterpret_cast<void*>(&detourFn)),
                 spec(0x1000, pro, reinterpret_cast<void*>(&detourFn))};
  EXPECT_FALSE(hs.install(img.base(), FakeImage::kSize, dup));
  EXPECT_EQ(img.bytes(0x1000, code.size()), code);

  std::array ok{spec(0x1000, pro, reinterpret_cast<void*>(&detourFn),
                     reinterpret_cast<void**>(&gOriginal))};
  ASSERT_TRUE(hs.install(img.base(), FakeImage::kSize, ok));
  EXPECT_EQ(reinterpret_cast<Fn>(img.base() + 0x1000)(), 2);
  EXPECT_TRUE(hs.removeAll());
  EXPECT_EQ(img.bytes(0x1000, code.size()), code);
}
