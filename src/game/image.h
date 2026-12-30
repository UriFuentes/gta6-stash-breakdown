#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// GTA VI Series X 1.0.2.1 identity (PE header fields).
inline constexpr std::uint32_t kTitleTimeDateStamp = 1794606036;
inline constexpr std::uint32_t kTitleSizeOfImage = 0x0B06D000;
// Some runners (Darner, Larp More Better) run a converted copy: the same code at the same
// addresses, with sections of their own added at the end.
inline constexpr std::uint32_t kMaxAddedSections = 0x02000000;
inline constexpr std::uint64_t kTitlePreferredBase = 0x140000000;

struct ImageInfo {
  std::uintptr_t base;
  std::size_t size;
};

// Pure: true only for the PE header of build 1.0.2.1 (MZ, PE\0\0, PE32+,
// TimeDateStamp, SizeOfImage of the original or of a converted copy). `header` needs at least
// the first 0x400 bytes (anything shorter or malformed returns false). The code itself is
// checked later, function by function.
// ImageBase must be the preferred base, or (for an in-memory header, where the
// loader rewrites it after relocating) equal to `actualBase` when that is
// non-zero. Pass 0 for an on-disk file.
bool imageMatches(std::span<const std::byte> header, std::uintptr_t actualBase = 0);

// Whether the code at `live` is the expected code. Runners that load the game as a library have
// to change how it finds its thread's storage (`mov eax, [_tls_index]; mov reg, gs:[58h]`).
// Only the forms VODKA, Vodka Continued and Larp More Better write there are allowed.
bool codeMatches(std::span<const std::uint8_t, 16> live, std::span<const std::uint8_t, 16> expected);

// Walks VirtualQuery regions and returns the first committed MZ image that is
// not this module and passes imageMatches. Polls until `timeout` expires.
std::optional<ImageInfo> findTitleImage(std::chrono::milliseconds timeout);
