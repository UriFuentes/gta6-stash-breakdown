#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// GTA VI Series X 1.0.2.1 identity (PE header fields).
inline constexpr std::uint32_t kTitleTimeDateStamp = 1794606036;
inline constexpr std::uint32_t kTitleSizeOfImage = 0x0B06D000;
// Darner's converted darner.exe: identical .text, plus the .pcdata/.pctext sections.
inline constexpr std::uint32_t kDarnerSizeOfImage = 0x0B073000;
inline constexpr std::uint64_t kTitlePreferredBase = 0x140000000;

struct ImageInfo {
  std::uintptr_t base;
  std::size_t size;
};

// Pure: true only for the PE header of build 1.0.2.1 (MZ, PE\0\0, PE32+,
// TimeDateStamp, SizeOfImage of the original or of Darner's conversion). `header` needs at least the first 0x400 bytes
// (anything shorter or malformed returns false). Identity is timestamp + size.
// ImageBase must be the preferred base, or (for an in-memory header, where the
// loader rewrites it after relocating) equal to `actualBase` when that is
// non-zero. Pass 0 for an on-disk file.
bool imageMatches(std::span<const std::byte> header, std::uintptr_t actualBase = 0);

// Walks VirtualQuery regions and returns the first committed MZ image that is
// not this module and passes imageMatches. Polls until `timeout` expires.
std::optional<ImageInfo> findTitleImage(std::chrono::milliseconds timeout);
