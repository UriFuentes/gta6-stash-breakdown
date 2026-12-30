#include "game/hookset.h"

#include <MinHook.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "game/vodka_owned.h"
#include "plugin/log.h"

namespace {

// Logs and returns false for any non-OK MinHook status.
bool mhOk(MH_STATUS st, const char* what) {
  if (st == MH_OK) return true;
  logLine(std::string(what) + " failed: " + MH_StatusToString(st));
  return false;
}

}  // namespace

bool HookSet::install(std::uintptr_t base, std::size_t imageSize,
                      std::span<const HookSpec> specs) {
  if (initialised_ || specs.empty()) return false;

  // Phase 1: pure checks, nothing is touched.
  for (const HookSpec& s : specs) {
    if (std::ranges::find(kVodkaOwnedRvas, s.rva) != kVodkaOwnedRvas.end()) {
      logLine("hook refused: VODKA-owned rva " + std::to_string(s.rva));
      return false;
    }
    if (s.prologue.empty() || !s.detour) {
      logLine("hook refused: empty prologue or null detour at rva " + std::to_string(s.rva));
      return false;
    }
    if (static_cast<std::uint64_t>(s.rva) + s.prologue.size() > imageSize) {
      logLine("hook refused: rva out of image range " + std::to_string(s.rva));
      return false;
    }
    if (std::memcmp(reinterpret_cast<const void*>(base + s.rva), s.prologue.data(),
                    s.prologue.size()) != 0) {
      logLine("hook refused: prologue mismatch at rva " + std::to_string(s.rva));
      return false;
    }
  }

  // Phase 2: create everything, then enable everything; roll back on failure.
  if (!mhOk(MH_Initialize(), "MH_Initialize")) return false;
  initialised_ = true;
  auto rollback = [this](const char* why) {
    logLine(std::string("hook install failed (") + why + "), rolling back");
    if (!removeAll()) logLine("rollback incomplete: the image may be left patched");
    return false;
  };
  for (const HookSpec& s : specs) {
    void* target = reinterpret_cast<void*>(base + s.rva);
    if (!mhOk(MH_CreateHook(target, s.detour, s.original), "MH_CreateHook"))
      return rollback(("create at rva " + std::to_string(s.rva)).c_str());
    targets_.push_back(target);
  }
  if (!mhOk(MH_EnableHook(MH_ALL_HOOKS), "MH_EnableHook")) return rollback("enable");
  return true;
}

std::size_t HookSet::installApis(std::span<const ApiHookSpec> specs, std::span<bool> ok) {
  std::size_t worked = 0;
  for (std::size_t i = 0; i < specs.size(); ++i) {
    const ApiHookSpec& a = specs[i];
    if (i < ok.size()) ok[i] = false;
    if (!initialised_ || !a.detour || !a.original) continue;
    void* target = nullptr;
    MH_STATUS st = MH_CreateHookApiEx(a.module, a.function, a.detour, a.original, &target);
    if (st == MH_OK) {
      st = MH_EnableHook(target);
      if (st == MH_OK) targets_.push_back(target);
      else MH_RemoveHook(target);
    }
    if (st == MH_OK) {
      ++worked;
      if (i < ok.size()) ok[i] = true;
    } else {
      *a.original = nullptr;
      char buf[160];
      std::snprintf(buf, sizeof buf, "api hook %ls!%s failed: %s", a.module, a.function,
                    MH_StatusToString(st));
      logLine(buf);
    }
  }
  return worked;
}

bool HookSet::removeAll() {
  if (!initialised_) return true;
  bool ok = mhOk(MH_DisableHook(MH_ALL_HOOKS), "MH_DisableHook");
  for (void* t : targets_) ok = mhOk(MH_RemoveHook(t), "MH_RemoveHook") && ok;
  targets_.clear();
  ok = mhOk(MH_Uninitialize(), "MH_Uninitialize") && ok;
  initialised_ = false;
  return ok;
}
