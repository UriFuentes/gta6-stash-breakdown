#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/rows.h"
#include "game/loot.h"
#include "game/money_texts.h"
#include "game/paint.h"
#include "game/widgets.h"

// The game's own functions the rows need. Plain pointers so tests can stand in for them.
struct HudFns {
  void* (*newShape)();
  void* (*newText)();
  std::uint8_t (*insertChild)(void* panel, void* child, std::uint32_t index);
  void (*markDirty)(void* widget, std::uint32_t flags);
  void (*setVisible)(void* widget, std::uint8_t visible);
  void (*setText)(void* widget, const char* text);
  void (*invalidateLayout)(void* widget);
  void* (*heapEnter)(void* saved, std::uint32_t heap);  // writes the previous heap to `saved`
  void (*heapLeave)(std::uintptr_t saved);
  void* (*heapAlloc)(std::uint64_t align, std::uint64_t size);
  void* (*bounds)(void* widget, float* xywh);
  void (*resolveFont)(void* text, void* out);
  std::uintptr_t (*styleOutline)(std::uintptr_t styles);
  std::uint8_t (*outlineFlags)(std::uintptr_t outline);
  void (*brushColour)(std::uintptr_t brush, std::uint32_t* out);
  bool (*adoptShape)(std::uintptr_t widget);
  bool (*adoptText)(std::uintptr_t widget);
  void (*setDrawing)(Drawing drawing);
  void (*setOutline)(const TextOutline& outline);
  std::uint32_t (*paintCount)();
};

// Shows what the stash bag's total is made of, under the total. The game's number itself cannot
// be read, so the rows are placed from the green ring beside it and show what is in the bags
// the player wears. Until that ring has been seen, a money text in the HUD that shows exactly
// what some part of the inventory is worth will do; its rows go away if they do not add up.
// The rows are four widgets of our own in a panel around the total. The game's widgets are
// read, never changed. One instance; call tick from the UI thread only.
class StashHud {
 public:
  using LogFn = std::function<void(const std::string&)>;
  StashHud(const HudFns& fns, LootReader reader, const MoneyTexts& texts, std::uintptr_t base,
           LogFn log)
      : fns_(fns), reader_(std::move(reader)), texts_(texts), base_(base), log_(std::move(log)) {}

  void tick(const rows::Settings& settings, std::uint64_t nowMs);
  bool found() const { return total_ != 0 || ring_ != 0; }
  // The ring of the bag's row, seen on screen. Goes before any total recognised by its amount.
  void offerRing(std::uintptr_t ring) { offered_ = ring; }

 private:
  struct Ours {
    std::uintptr_t panel = 0;
    std::uintptr_t shape = 0;
    std::array<std::uintptr_t, rows::kKinds> texts{};
  };
  struct Style {
    std::uint32_t font = 0;
    float size = 0;
    float unit = 0;   // root units to one mockup length
    float scale = 1;  // root units to one of the total's own
    bool operator==(const Style&) const = default;
  };

  bool alive(std::uintptr_t total) const;
  enum class Place { kNo, kMaybe, kHud };
  Place placeOf(std::uintptr_t total) const;
  void look(std::uint64_t nowMs);
  void skip(const MoneyTexts::Entry& t, const std::string& why);
  void bind(std::uintptr_t total);
  bool isBagRing(std::uintptr_t w) const;
  void bindRing(std::uintptr_t ring);
  void drop(const char* why);
  void refresh(std::uint64_t nowMs);
  void refreshCarried(std::uint64_t nowMs);
  std::uintptr_t anchor() const { return total_ ? total_ : ring_; }
  std::uintptr_t ammoText() const;
  std::uint32_t fontOf(std::uintptr_t text, float* size) const;
  void findBorder(std::uint64_t nowMs);
  void show(const rows::Settings& settings, std::uint64_t nowMs);
  void hide();
  bool present() const;
  widgets::Rect boundsOf(std::uintptr_t w) const;
  Style styleOf(const widgets::Rect& total) const;
  std::uintptr_t panelFor(const widgets::Rect& area) const;
  bool attach(std::uintptr_t panel);
  void place(std::uintptr_t w, const std::array<float, 4>& margins, std::uint32_t hAlign);
  void check(std::uint64_t nowMs);
  void logGroups(std::int64_t amount, const std::vector<LootGroup>& groups);
  void listGroups(const std::vector<LootGroup>& groups, std::size_t most);
  void say(const std::string& line) const { if (log_) log_(line); }

  HudFns fns_;
  LootReader reader_;
  const MoneyTexts& texts_;
  std::uintptr_t base_;
  LogFn log_;

  std::uintptr_t total_ = 0;  // the game's text widget
  std::uintptr_t ring_ = 0;   // or else the ring of its row
  std::uintptr_t offered_ = 0;
  std::uint32_t ringFont_ = 0;
  std::uint64_t ringShownMs_ = 0;  // on screen since
  bool listed_ = false;
  int carriedLines_ = 0;
  std::int64_t amount_ = -1;  // what it shows
  bool matched_ = false;      // values_ add up to amount_
  std::uint64_t amountMs_ = 0;
  std::uint64_t triedMs_ = 0;
  rows::Values values_{};

  Ours ours_;
  TextOutline border_;      // the border of the text ours are modelled on
  float borderSize_ = 0;    // and that text's font size; 0 = not known yet
  std::uint64_t borderMs_ = 0;
  bool saidNoBorder_ = false;
  TextOutline drawnBorder_;
  bool visible_ = false;
  std::array<std::string, rows::kKinds> shownText_{};
  std::array<bool, rows::kKinds> rowVisible_{};
  int opacity_ = -1;
  Style style_;
  rows::Settings drawnSettings_;
  rows::Values drawnValues_{};
  float drawnUnit_ = 0;
  std::uint8_t shapeOnScreen_ = 0;
  std::uint32_t paintsBefore_ = 0;
  std::uint64_t shownMs_ = 0;
  bool checked_ = false;
  bool saidNoPanel_ = false;
  int attachFailures_ = 0;

  std::uintptr_t maybe_ = 0;  // might be the total, seen since then
  std::uint64_t maybeMs_ = 0;
  std::uint64_t seenChanges_ = 0;
  std::uint64_t changeMs_ = 0;
  std::uint64_t lookedMs_ = 0;
  std::vector<std::int64_t> loggedAmounts_;
  std::set<std::pair<std::uintptr_t, std::string>> skipped_;
};
