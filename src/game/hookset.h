#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

struct HookSpec {
  std::uint32_t rva;                      // function entry, relative to image base
  std::span<const std::uint8_t> prologue; // bytes expected at the entry
  void* detour;
  void** original;                        // receives the trampoline (may be null)
};

// A hook on an exported function of a system DLL (user32, win32u). Not game memory.
struct ApiHookSpec {
  const wchar_t* module;
  const char* function;
  void* detour;
  void** original;  // receives the trampoline; set to null if this hook failed
};

// All-or-nothing MinHook installation. install() first verifies every
// prologue and rejects VODKA-owned RVAs; only then does it create and enable
// the hooks. Any failure rolls back. Every spec's [rva, rva+prologue.size())
// must lie inside [0, imageSize), else install refuses without reading memory.
class HookSet {
 public:
  bool install(std::uintptr_t base, std::size_t imageSize, std::span<const HookSpec> specs);
  // After a successful install(): hooks each export on its own. A failure only disables that
  // hook (its `original` is nulled and ok[i] is false); the rest stay. Returns how many worked.
  std::size_t installApis(std::span<const ApiHookSpec> specs, std::span<bool> ok);
  // Returns true only if every MinHook step succeeded (targets restored).
  bool removeAll();

 private:
  std::vector<void*> targets_;
  bool initialised_ = false;
};
