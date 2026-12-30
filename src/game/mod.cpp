#include "game/mod.h"

#include <windows.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <optional>

#include "game/addresses.h"
#include "game/hookset.h"
#include "game/hud_scan.h"
#include "game/icon_probe.h"
#include "game/paint.h"
#include "game/safe_mem.h"
#include "game/stash_hud.h"
#include "game/text_notes.h"
#include "game/guarded.h"
#include "game/widgets.h"
#include "plugin/log.h"

namespace {

using SetTextFn = void (*)(void*, const char*);
using LabelTextFn = const char* (*)(void*);
using DestroyFn = void (*)(void*);
using TickFn = void (*)(void*);

std::uintptr_t gBase = 0;
SetTextFn gOrigSetText = nullptr;
LabelTextFn gOrigLabelText = nullptr;
DestroyFn gOrigDestroy = nullptr;
TickFn gOrigTick = nullptr;
MoneyTexts gTexts;
std::optional<IconProbe> gProbe;
std::optional<TextNotes> gNotes;
std::optional<StashHud> gHud;
std::optional<HudScan> gScan;
HookSet gHooks;
std::mutex gSettingsMutex;
rows::Settings gSettings;
std::uint64_t gLastTickMs = 0;

void noteText(void* widget, const char* text) {
  char copy[128]{};  // a longer text is neither an amount nor a word we know
  if (!text || !widget || !safeCopy(copy, text, 1)) return;
  const std::size_t n = strnlen(text, sizeof copy);
  if (n >= sizeof copy) return gTexts.forget(reinterpret_cast<std::uintptr_t>(widget));
  const std::string_view s(text, n);
  gTexts.note(reinterpret_cast<std::uintptr_t>(widget), s);
  gProbe->note(reinterpret_cast<std::uintptr_t>(widget), s);
  gNotes->note(reinterpret_cast<std::uintptr_t>(widget), s);
}

void onSetText(void* widget, const char* text) {
  gOrigSetText(widget, text);
  noteText(widget, text);
}

const char* onLabelText(void* widget) {
  const char* text = gOrigLabelText(widget);
  noteText(widget, text);
  return text;
}

// What a text widget shows right now.
std::string textOf(std::uintptr_t widget) {
  std::uintptr_t string = 0;
  if (readAt(widget + widget::kString, string) && string) return widgets::readString(string);
  const char* text = nullptr;
  if (!widgets::labelOf(widget) ||
      !guardedCall(text, gOrigLabelText, reinterpret_cast<void*>(widget)))
    return {};
  return widgets::readString(reinterpret_cast<std::uintptr_t>(text));
}

void onDestroyText(void* widget) {
  gTexts.forget(reinterpret_cast<std::uintptr_t>(widget));
  gOrigDestroy(widget);
}

void onMinimapTick(void* minimap) {
  const std::uint64_t now = GetTickCount64();
  if (now != gLastTickMs) {  // there can be more than one minimap
    if (!gLastTickMs) logLine("minimap running");
    gLastTickMs = now;
    rows::Settings settings;
    {
      std::lock_guard lock(gSettingsMutex);
      settings = gSettings;
    }
    gProbe->tick(now);
    gNotes->tick(now);
    if (!gHud->found()) {
      gScan->tick(reinterpret_cast<std::uintptr_t>(minimap), now);
      gHud->offerRing(gScan->bagRing());
    }
    gHud->tick(settings, now);
  }
  gOrigTick(minimap);
}

template <class F>
F gameFn(const rva::Fn& f) {
  return reinterpret_cast<F>(gBase + f.rva);
}

bool replaceEntry(std::uintptr_t at, std::uintptr_t expected, std::uintptr_t value) {
  std::uintptr_t now = 0;
  DWORD old = 0;
  if (!readAt(at, now) || now != expected ||
      !VirtualProtect(reinterpret_cast<void*>(at), sizeof value, PAGE_READWRITE, &old))
    return false;
  InterlockedExchange64(reinterpret_cast<volatile LONG64*>(at), static_cast<LONG64>(value));
  VirtualProtect(reinterpret_cast<void*>(at), sizeof value, old, &old);
  return true;
}

}  // namespace

void modSetSettings(const rows::Settings& settings) {
  std::lock_guard lock(gSettingsMutex);
  gSettings = settings;
}

bool modStart(const ImageInfo& image, const rows::Settings& settings) {
  gBase = image.base;
  modSetSettings(settings);
  for (const rva::Fn& f : rva::kAll) {
    rva::Bytes16 live;
    std::memcpy(live.data(), reinterpret_cast<const void*>(gBase + f.rva), live.size());
    if (!codeMatches(live, f.bytes)) {
      char b[96];
      std::snprintf(b, sizeof b, "unexpected code at rva 0x%08X: mod idle", f.rva);
      logLine(b);
      return false;
    }
  }
  const PaintFns paint{gameFn<void (*)(void*, void*)>(rva::kWidgetRender),
                       gameFn<void (*)(void*, void*)>(rva::kTextRender),
                       gameFn<void (*)(void*, std::uint32_t)>(rva::kSetNodeColour),
                       gameFn<std::uint8_t (*)(void*)>(rva::kNodeValid),
                       gameFn<void (*)(void*, std::uint64_t)>(rva::kReserveBytes),
                       gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowFills),
                       gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowStrokes),
                       gameFn<void (*)(void*, void*)>(rva::kSetNodePath),
                       gameFn<void (*)(void*, const char*, double, std::uint8_t)>(rva::kSetNumber),
                       gBase + rva::kShapeAllocator,
                       gBase + rva::kPathVtable};
  if (!paintInit(paint, gBase + rva::kShapeVtable, gBase + rva::kShapeRender.rva,
                 gBase + rva::kTextVtable)) {
    logLine("widget classes not as expected: mod idle");
    return false;
  }
  const LootFns loot{
      gameFn<std::uintptr_t (*)()>(rva::kPlayerInventory),
      gameFn<std::uintptr_t (*)(std::uintptr_t, const std::uint64_t*)>(rva::kChildrenOf),
      gameFn<std::uintptr_t (*)()>(rva::kLootConfig),
      gameFn<void (*)(std::uintptr_t, std::uint16_t, std::uint32_t*, std::uintptr_t,
                      std::uintptr_t)>(rva::kClassify),
      gameFn<std::uintptr_t (*)(std::uintptr_t, std::uint16_t, std::uint32_t)>(rva::kPriceFor),
      gameFn<std::int64_t (*)(std::uintptr_t, std::int64_t)>(rva::kPriceValue),
      gBase + rva::kLootConfigOwner,
      gBase + rva::kPrices,
      gBase + rva::kShopNarcotics,
      gBase + rva::kShopJewelry,
      gBase + rva::kShopBills};
  const HudFns hud{gameFn<void* (*)()>(rva::kNewShape),
                   gameFn<void* (*)()>(rva::kNewText),
                   gameFn<std::uint8_t (*)(void*, void*, std::uint32_t)>(rva::kInsertChild),
                   gameFn<void (*)(void*, std::uint32_t)>(rva::kMarkDirty),
                   gameFn<void (*)(void*, std::uint8_t)>(rva::kSetVisible),
                   [](void* w, const char* t) { gOrigSetText(w, t); },
                   gameFn<void (*)(void*)>(rva::kInvalidateLayout),
                   gameFn<void* (*)(void*, std::uint32_t)>(rva::kHeapEnter),
                   gameFn<void (*)(std::uintptr_t)>(rva::kHeapLeave),
                   gameFn<void* (*)(std::uint64_t, std::uint64_t)>(rva::kHeapAlloc),
                   gameFn<void* (*)(void*, float*)>(rva::kBounds),
                   gameFn<void (*)(void*, void*)>(rva::kResolveFont),
                   gameFn<std::uintptr_t (*)(std::uintptr_t)>(rva::kStyleOutline),
                   gameFn<std::uint8_t (*)(std::uintptr_t)>(rva::kOutlineFlags),
                   gameFn<void (*)(std::uintptr_t, std::uint32_t*)>(rva::kBrushColour),
                   &paintAdoptShape,
                   &paintAdoptText,
                   &paintSet,
                   &paintSetOutline,
                   &paintCount};
  const auto log = [](const std::string& s) { logLine(s); };
  gProbe.emplace(gBase, log);
  gNotes.emplace(gBase, log);
  gScan.emplace(gBase, gTexts, textOf, log);
  gHud.emplace(hud, LootReader(loot), gTexts, gBase, log);

  const std::array specs{HookSpec{rva::kSetText.rva, rva::kSetText.bytes,
                                  reinterpret_cast<void*>(&onSetText),
                                  reinterpret_cast<void**>(&gOrigSetText)},
                         HookSpec{rva::kLabelText.rva, rva::kLabelText.bytes,
                                  reinterpret_cast<void*>(&onLabelText),
                                  reinterpret_cast<void**>(&gOrigLabelText)},
                         HookSpec{rva::kDestroyText.rva, rva::kDestroyText.bytes,
                                  reinterpret_cast<void*>(&onDestroyText),
                                  reinterpret_cast<void**>(&gOrigDestroy)}};
  if (!gHooks.install(gBase, image.size, specs)) {
    logLine("hooks not installed: mod idle");
    return false;
  }
  gOrigTick = reinterpret_cast<TickFn>(gBase + rva::kMinimapTick);
  if (!replaceEntry(gBase + rva::kMinimapTickEntry, gBase + rva::kMinimapTick,
                    reinterpret_cast<std::uintptr_t>(&onMinimapTick))) {
    logLine("minimap class not as expected: mod idle");
    gHooks.removeAll();
    return false;
  }
  logLine("hooks installed");
  return true;
}
