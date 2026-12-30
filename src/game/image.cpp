#include "game/image.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <thread>

namespace {

template <class T>
bool readAt(std::span<const std::byte> h, std::size_t off, T& out) {
  if (off > h.size() || h.size() - off < sizeof(T)) return false;
  std::memcpy(&out, h.data() + off, sizeof(T));
  return true;
}

HMODULE thisModule() {
  HMODULE self = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&thisModule), &self);
  return self;
}

std::optional<ImageInfo> scanOnce(HMODULE self) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  auto* addr = static_cast<const std::byte*>(si.lpMinimumApplicationAddress);
  auto* end = static_cast<const std::byte*>(si.lpMaximumApplicationAddress);
  while (addr < end) {
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) break;
    auto* regionEnd = static_cast<const std::byte*>(mbi.BaseAddress) + mbi.RegionSize;
    const bool readable = mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
    if (readable && mbi.BaseAddress == mbi.AllocationBase &&
        mbi.AllocationBase != static_cast<void*>(self) && mbi.RegionSize >= 0x400) {
      std::byte hdr[0x400];
      SIZE_T got = 0;
      if (ReadProcessMemory(GetCurrentProcess(), mbi.BaseAddress, hdr, sizeof(hdr), &got) &&
          got == sizeof(hdr) &&
          imageMatches(hdr, reinterpret_cast<std::uintptr_t>(mbi.BaseAddress))) {
        return ImageInfo{reinterpret_cast<std::uintptr_t>(mbi.BaseAddress), kTitleSizeOfImage};
      }
    }
    if (regionEnd <= addr) break;
    addr = regionEnd;
  }
  return std::nullopt;
}

}  // namespace

bool imageMatches(std::span<const std::byte> h, std::uintptr_t actualBase) {
  std::uint16_t mz = 0;
  std::uint32_t peOff = 0;
  if (!readAt(h, 0, mz) || mz != 0x5A4D) return false;
  if (!readAt(h, 0x3C, peOff) || peOff > 0x200) return false;
  std::uint32_t sig = 0;
  std::uint32_t stamp = 0;
  std::uint16_t magic = 0;
  std::uint32_t sizeOfImage = 0;
  std::uint64_t base = 0;
  if (!readAt(h, peOff, sig) || sig != 0x00004550) return false;
  if (!readAt(h, peOff + 8, stamp)) return false;                 // FileHeader.TimeDateStamp
  if (!readAt(h, peOff + 24, magic) || magic != 0x20B) return false;  // PE32+
  if (!readAt(h, peOff + 24 + 24, base)) return false;            // OptionalHeader.ImageBase
  if (!readAt(h, peOff + 24 + 56, sizeOfImage)) return false;     // OptionalHeader.SizeOfImage
  const bool baseOk = base == kTitlePreferredBase || (actualBase != 0 && base == actualBase);
  const bool sizeOk =
      sizeOfImage >= kTitleSizeOfImage && sizeOfImage <= kTitleSizeOfImage + kMaxAddedSections;
  return stamp == kTitleTimeDateStamp && sizeOk && baseOk;
}

bool codeMatches(std::span<const std::uint8_t, 16> live, std::span<const std::uint8_t, 16> expected) {
  constexpr std::size_t kIndexLoad = 6;  // mov eax, [_tls_index]
  const auto same = [&](std::size_t from, std::size_t to) {
    return std::equal(live.begin() + from, live.begin() + to, expected.begin() + from);
  };
  const auto threadLoad = [](std::span<const std::uint8_t, 16> code, std::size_t at) {
    return at + 3 <= code.size() && code[at] == 0x65 &&
           (code[at + 1] == 0x48 || code[at + 1] == 0x4C) && code[at + 2] == 0x8B;
  };
  // Where the function starts reading its thread's storage, if it does so this early.
  std::size_t at = 0;
  while (at < expected.size() && !(expected[at] == 0x8B && threadLoad(expected, at + kIndexLoad)))
    ++at;
  if (at == expected.size()) return same(0, at);
  if (!same(0, at)) return false;
  // The whole check skipped with a jump, or replaced by the load that follows it.
  if (live[at] == 0xEB || threadLoad(live, at)) return true;
  // Otherwise the index is still read, or known to be 0, and the load may be a call.
  constexpr std::array<std::uint8_t, kIndexLoad> kZero{0xB8, 0, 0, 0, 0, 0x90};
  const std::size_t load = at + kIndexLoad;
  if (!same(at, load) && !std::equal(kZero.begin(), kZero.end(), live.begin() + at)) return false;
  return live[load] == 0xE8 || same(load, live.size());
}

std::optional<ImageInfo> findTitleImage(std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  const HMODULE self = thisModule();
  for (;;) {
    if (auto r = scanOnce(self)) return r;
    if (std::chrono::steady_clock::now() >= deadline) return std::nullopt;
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
  }
}
