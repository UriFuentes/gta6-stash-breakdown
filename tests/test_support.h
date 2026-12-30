#pragma once
#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "game/hookset.h"

// Builds a minimal PE32+ header of 0x400 bytes.
inline std::vector<std::byte> makePeHeader(std::uint32_t timestamp, std::uint32_t sizeOfImage,
                                           std::uint64_t imageBase = 0x140000000) {
  std::vector<std::byte> h(0x400, std::byte{0});
  auto put = [&](std::size_t off, auto v) { std::memcpy(h.data() + off, &v, sizeof(v)); };
  put(0, std::uint16_t{0x5A4D});
  put(0x3C, std::uint32_t{0x80});
  put(0x80, std::uint32_t{0x00004550});
  put(0x80 + 8, timestamp);
  put(0x80 + 24, std::uint16_t{0x20B});
  put(0x80 + 24 + 24, imageBase);
  put(0x80 + 24 + 56, sizeOfImage);
  return h;
}

// A VirtualAlloc'd RWX region standing in for the game image.
class FakeImage {
 public:
  static constexpr std::size_t kSize = 0x10000;
  FakeImage() {
    mem_ = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, kSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
  }
  ~FakeImage() { VirtualFree(mem_, 0, MEM_RELEASE); }
  FakeImage(const FakeImage&) = delete;
  FakeImage& operator=(const FakeImage&) = delete;

  std::uintptr_t base() const { return reinterpret_cast<std::uintptr_t>(mem_); }
  void put(std::uint32_t rva, std::vector<std::uint8_t> bytes) {
    std::memcpy(mem_ + rva, bytes.data(), bytes.size());
  }
  std::vector<std::uint8_t> bytes(std::uint32_t rva, std::size_t n) const {
    return {mem_ + rva, mem_ + rva + n};
  }

 private:
  std::uint8_t* mem_;
};

// Keeps prologue storage alive for the lifetime of the spec.
inline HookSpec spec(std::uint32_t rva, std::vector<std::uint8_t> prologue, void* detour,
                     void** original = nullptr) {
  static std::vector<std::vector<std::uint8_t>> keep;
  keep.reserve(4096);  // first call fixes capacity; spans stay valid for test-sized runs
  keep.push_back(std::move(prologue));
  return HookSpec{rva, keep.back(), detour, original};
}
