#include "game/stash_hud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/money.h"
#include "game/addresses.h"
#include "game/guarded.h"
#include "game/safe_mem.h"

namespace {

using widgets::Rect;

// Names for our widgets; any values the game does not use in that panel.
constexpr std::uint32_t kShapeName = 0x53424401;
constexpr std::uint32_t kTextName = 0x53424402;  // and the two after it

constexpr std::uint32_t kStart = 0, kEnd = 2;  // alignment
constexpr std::uint64_t kTryMs = 250;       // between two looks at the inventory
constexpr std::uint64_t kSettleMs = 10000;  // this long after the last change, look
constexpr std::uint64_t kIdleMs = 3000;     // only this often
constexpr std::uint64_t kStaleMs = 3000;    // old rows may stay up while the total counts up
constexpr std::uint64_t kCheckMs = 3000;
constexpr std::uint64_t kCarriedMs = 500;  // between two looks at what the player carries
constexpr std::uint64_t kListMs = 2000;
constexpr std::uint64_t kBorderMs = 1000;
constexpr float kUsualBorder = 0.09f;  // of the font size, while the game's is not known
constexpr std::uint64_t kMaybeMs = 2000;  // a less certain counter must stay this long
constexpr int kMaxAttachFailures = 3;  // each may leave a few hidden widgets behind
constexpr float kCapOfSize = 0.70f;  // capitals against the font size, where not measurable

// Lists and scrolling areas. Menus and shops put their prices in these.
constexpr std::array<std::uint32_t, 4> kLists{0x06311FE0, 0x063112E0, 0x06312440, 0x0631B060};

void* ptr(std::uintptr_t a) { return reinterpret_cast<void*>(a); }

void copyField(std::uintptr_t to, std::uintptr_t from, std::uint32_t at, std::size_t n) {
  safeCopy(ptr(to + at), ptr(from + at), n);
}

bool holdsRows(std::uint32_t cls) { return cls == rva::kPanelVtable || cls == rva::kLayerVtable; }

// Whether a progress ring sits within a few steps of `from`: the bag icon has one.
bool ringBelow(std::uintptr_t from, std::uintptr_t base, int depth, int& budget) {
  for (std::uintptr_t c : widgets::childrenOf(from)) {
    if (--budget < 0) return false;
    if (widgets::classOf(c, base) == rva::kRingVtable) return true;
    if (depth > 0 && ringBelow(c, base, depth - 1, budget)) return true;
  }
  return false;
}

}  // namespace

Rect StashHud::boundsOf(std::uintptr_t w) const {
  float v[4]{};
  void* ignored = nullptr;
  if (!guardedCall(ignored, fns_.bounds, ptr(w), static_cast<float*>(v))) return {};
  for (float f : v)
    if (!std::isfinite(f)) return {};
  return {v[0], v[1], v[2], v[3]};
}

// Widgets come and go with their screens. One that is destroyed or shows something else is
// taken off the list of money texts at that moment.
bool StashHud::alive(std::uintptr_t w) const {
  std::uintptr_t string = 0;
  return w && texts_.find(w) && widgets::isText(w, base_) && widgets::parentOf(w) &&
         readAt(w + widget::kString, string) && (string || widgets::labelOf(w));
}

// Shops and menus show money too. The HUD's counter has the bag's ring beside it or, failing
// that, sits in the top right of the screen. Elsewhere on the right it might still be it, if it
// is not part of a list.
StashHud::Place StashHud::placeOf(std::uintptr_t w) const {
  std::uintptr_t p = w, root = w;
  for (int i = 0; i < 3 && (p = widgets::parentOf(p)) != 0; ++i) {
    int budget = 80;
    if (ringBelow(p, base_, 3, budget)) return Place::kHud;
  }
  bool list = false;
  for (int i = 0; i < 64 && (p = widgets::parentOf(root)) != 0; ++i) {
    root = p;
    list = list || std::ranges::find(kLists, widgets::classOf(p, base_)) != kLists.end();
  }
  const Rect screen = boundsOf(root), text = boundsOf(w);
  if (screen.w <= 0 || text.w <= 0 || text.x + text.w <= screen.x + screen.w * 0.6f)
    return Place::kNo;
  if (text.y < screen.y + screen.h * 0.45f) return Place::kHud;
  return list ? Place::kNo : Place::kMaybe;
}

void StashHud::tick(const rows::Settings& settings, std::uint64_t nowMs) {
  if (total_ && !alive(total_)) drop("the total is gone");
  if (ring_ && !isBagRing(ring_)) drop("the bag's ring is gone");
  if (!ring_ && isBagRing(offered_)) {
    if (total_) drop("the bag's own row is on screen");
    bindRing(offered_);
  }
  if (!anchor()) look(nowMs);
  offered_ = 0;
  if (!anchor()) return;
  if (total_) refresh(nowMs);
  else refreshCarried(nowMs);
  show(settings, nowMs);
  check(nowMs);
}

// Looks for the counter that shows what the player carries.
void StashHud::look(std::uint64_t nowMs) {
  if (const auto changes = texts_.changes(); changes != seenChanges_) {
    seenChanges_ = changes;
    changeMs_ = nowMs;
  }
  const bool settled = nowMs - changeMs_ > kSettleMs;
  if (nowMs - lookedMs_ < (settled ? kIdleMs : kTryMs)) return;
  lookedMs_ = nowMs;
  const auto texts = texts_.all();
  if (texts.empty()) return;

  std::vector<MoneyTexts::Entry> candidates;
  for (const auto& t : texts) {
    std::uint32_t name = 0;
    readAt(t.widget + widget::kNameHash, name);
    if (t.amount <= 0 || (name >= kTextName && name < kTextName + rows::kKinds)) continue;
    if (!alive(t.widget)) {
      skip(t, "not a text in the UI");
    } else if (!widgets::isShown(t.widget)) {
      skip(t, "not on screen");
    } else {
      candidates.push_back(t);
    }
  }
  if (candidates.empty()) return;
  const auto groups = reader_.read();
  std::uintptr_t maybe = 0;
  for (const auto& c : candidates) {
    if (!LootReader::worth(groups, c.amount)) continue;
    const Place place = placeOf(c.widget);
    if (place == Place::kHud) return bind(c.widget);
    if (place == Place::kMaybe) {
      if (!maybe || c.widget == maybe_) maybe = c.widget;
      continue;
    }
    const Rect r = boundsOf(c.widget);
    char b[120];
    std::snprintf(b, sizeof b, "right amount, but not where the HUD's counter is: %.0f,%.0f %.0fx%.0f in ",
                  r.x, r.y, r.w, r.h);
    skip(c, b + widgets::chain(c.widget, base_, 12));
  }
  if (maybe != maybe_) maybeMs_ = nowMs;
  maybe_ = maybe;
  if (maybe && nowMs - maybeMs_ >= kMaybeMs) return bind(maybe);
  // Useful when the bag's counter is there but never recognised.
  if (nowMs - changeMs_ > kStaleMs)
    for (const auto& c : candidates)
      if (!LootReader::worth(groups, c.amount)) logGroups(c.amount, groups);
}

// Why a money text is not the total. Each reason once per widget.
void StashHud::skip(const MoneyTexts::Entry& t, const std::string& why) {
  if (skipped_.size() >= 40 || !skipped_.insert({t.widget, why}).second) return;
  say("skipped " + formatMoney(t.amount) + ": " + why);
}

void StashHud::bind(std::uintptr_t total) {
  total_ = total;
  amount_ = -1;
  matched_ = false;
  triedMs_ = 0;
  const Rect r = boundsOf(total);
  char b[160];
  std::snprintf(b, sizeof b, "stash bag total found, label %08X, at %.0f,%.0f %.0fx%.0f: ",
                widgets::labelOf(total), r.x, r.y, r.w, r.h);
  say(b + widgets::chain(total, base_, 12));
}

bool StashHud::isBagRing(std::uintptr_t w) const {
  return w && widgets::classOf(w, base_) == rva::kRingVtable && widgets::isNamed(w, hud::kBagRing);
}

void StashHud::bindRing(std::uintptr_t ring) {
  ring_ = ring;
  values_ = {};
  amount_ = -1;
  matched_ = false;
  triedMs_ = 0;
  ringShownMs_ = 0;
  float size = 0;
  const std::uintptr_t ammo = ammoText();
  ringFont_ = fontOf(ammo, &size);
  const Rect r = boundsOf(ring);
  char b[200];
  std::snprintf(b, sizeof b, "stash bag ring found at %.0f,%.0f %.0fx%.0f; ammo %s, font %08X size %.1f",
                r.x, r.y, r.w, r.h, ammo ? "found" : "not found", ringFont_, size);
  say(b);
}

// The ammo is in the same column as the bag's row and has the same font.
std::uintptr_t StashHud::ammoText() const {
  std::uintptr_t column = ring_;
  for (std::size_t i = 0; i + 1 < hud::kBagRing.size() + hud::kColumnAbove; ++i)
    column = widgets::parentOf(column);
  std::vector<std::uintptr_t> todo{column};
  for (std::size_t i = 0; i < todo.size() && i < 600; ++i) {
    std::uint32_t name = 0;
    if (widgets::isText(todo[i], base_) && readAt(todo[i] + widget::kNameHash, name) &&
        std::ranges::find(hud::kAmmoTexts, name) != hud::kAmmoTexts.end())
      return todo[i];
    for (std::uintptr_t c : widgets::childrenOf(todo[i])) todo.push_back(c);
  }
  return 0;
}

std::uint32_t StashHud::fontOf(std::uintptr_t text, float* size) const {
  alignas(8) std::uint8_t out[0x60]{};
  std::uint32_t font = 0;
  if (!text || !guardedRun(fns_.resolveFont, ptr(text), static_cast<void*>(out))) return 0;
  safeCopy(&font, out + 0x04, 4);
  safeCopy(size, out + 0x08, 4);
  return font;
}

// The game's numbers have a dark border. Its values come from the text ours are modelled on.
void StashHud::findBorder(std::uint64_t nowMs) {
  if (borderSize_ > 0 || (borderMs_ && nowMs - borderMs_ < kBorderMs)) return;
  borderMs_ = nowMs;
  const std::uintptr_t like = total_ ? total_ : ammoText();
  float size = 0;
  if (!like || !fontOf(like, &size) || !(size >= 4 && size <= 400)) return;
  std::uintptr_t own = 0, styles = 0, brush = 0;
  readAt(like + widget::kOutline, own);
  if (!own && readAt(like + widget::kStyles, styles)) guardedCall(own, fns_.styleOutline, styles);
  TextOutline o;
  std::uint8_t flags = 0;
  std::uint32_t abgr = 0;
  const bool found = own && readAt(own + outline::kWidth, o.width) &&
                     readAt(own + outline::kMiter, o.miter) && o.width > 0 && o.width < size &&
                     std::isfinite(o.miter) && guardedCall(flags, fns_.outlineFlags, own) &&
                     readAt(own + outline::kBrush, brush) && brush &&
                     guardedRun(fns_.brushColour, brush, &abgr);
  char b[160];
  if (!found) {
    if (!saidNoBorder_) say("the ammo text has no border that can be read: using a plain black one");
    saidNoBorder_ = true;
    return;
  }
  o.flags = flags;
  o.argb = (abgr & 0xFF00FF00) | (abgr & 0xFF) << 16 | (abgr >> 16 & 0xFF);
  border_ = o;
  borderSize_ = size;
  std::snprintf(b, sizeof b, "border like the game's: %.2f at font size %.1f, colour %08X, miter %.1f, flags %X",
                o.width, size, o.argb, o.miter, o.flags);
  say(b);
}

void StashHud::refreshCarried(std::uint64_t nowMs) {
  if (!widgets::isShown(ring_)) {
    triedMs_ = 0;  // look at once when it comes back
    ringShownMs_ = 0;
    return;
  }
  if (!ringShownMs_) ringShownMs_ = nowMs;
  if (nowMs - triedMs_ < kCarriedMs) return;
  triedMs_ = nowMs;
  const auto groups = reader_.read();
  const LootGroup g = LootReader::carried(groups).value_or(LootGroup{});
  if (!ringFont_) {
    float size = 0;
    ringFont_ = fontOf(ammoText(), &size);
  }
  if (!matched_ || g.values != values_ || g.total() != amount_) {
    char b[200];
    std::snprintf(b, sizeof b, "carried %s = narcotics %s + jewelry %s + marked bills %s + other %s (%d items in %08X/%08X)",
                  formatMoney(g.total()).c_str(), formatMoney(g.values[rows::kNarcotics]).c_str(),
                  formatMoney(g.values[rows::kJewelry]).c_str(),
                  formatMoney(g.values[rows::kMarkedBills]).c_str(), formatMoney(g.other).c_str(),
                  g.items, g.container, g.slot);
    if (carriedLines_ < 60) ++carriedLines_, say(b);
  }
  values_ = g.values;
  amount_ = g.total();
  amountMs_ = nowMs;
  matched_ = true;
  if (listed_ || nowMs - ringShownMs_ < kListMs) return;
  // Once, to see from the log where everything is if the rows are ever wrong.
  listed_ = true;
  say(reader_.summary() + "; places with goods:");
  listGroups(groups, 40);
}

void StashHud::drop(const char* why) {
  say(std::string("rows off: ") + why);
  hide();
  ours_ = {};  // the next total may be in another panel; ours are found again by name
  total_ = 0;
  ring_ = 0;
  matched_ = false;
  lookedMs_ = 0;
  changeMs_ = 0;
  seenChanges_ = 0;
}

void StashHud::refresh(std::uint64_t nowMs) {
  const auto now = texts_.find(total_);
  if (!now) return drop("the total no longer shows money");
  if (now->amount != amount_) {
    amount_ = now->amount;
    amountMs_ = nowMs;
    matched_ = false;
  }
  if (matched_) return;
  if (amount_ == 0) {
    values_ = {};
    matched_ = true;
    return;
  }
  const bool settled = nowMs - amountMs_ > kSettleMs;
  if (nowMs - triedMs_ < (settled ? kIdleMs : kTryMs)) return;
  triedMs_ = nowMs;
  const auto groups = reader_.read();
  if (const auto g = LootReader::worth(groups, amount_)) {
    values_ = g->values;
    matched_ = true;
    char b[200];
    std::snprintf(b, sizeof b,
                  "%s = narcotics %s + jewelry %s + marked bills %s + other %s (%d items in "
                  "%08X/%08X)",
                  formatMoney(amount_).c_str(), formatMoney(values_[rows::kNarcotics]).c_str(),
                  formatMoney(values_[rows::kJewelry]).c_str(),
                  formatMoney(values_[rows::kMarkedBills]).c_str(), formatMoney(g->other).c_str(),
                  g->items, g->container, g->slot);
    say(b);
  } else if (nowMs - amountMs_ > kStaleMs) {
    logGroups(amount_, groups);
  }
}

void StashHud::logGroups(std::int64_t amount, const std::vector<LootGroup>& groups) {
  if (loggedAmounts_.size() >= 12 ||
      std::ranges::find(loggedAmounts_, amount) != loggedAmounts_.end())
    return;
  loggedAmounts_.push_back(amount);
  say(reader_.summary());
  say("nothing carried is worth " + formatMoney(amount) + "; found " +
      std::to_string(groups.size()) + " places with goods:");
  listGroups(groups, 16);
}

void StashHud::listGroups(const std::vector<LootGroup>& groups, std::size_t most) {
  for (std::size_t i = 0; i < std::min(groups.size(), most); ++i) {
    const LootGroup& g = groups[i];
    char b[200];
    std::snprintf(b, sizeof b, "  %08X/%08X: narcotics %lld, jewelry %lld, bills %lld, other %lld, %d items",
                  g.container, g.slot, g.values[0], g.values[1], g.values[2], g.other, g.items);
    say(b);
  }
}

StashHud::Style StashHud::styleOf(const Rect& total) const {
  Style s;
  if (!total_) {  // `total` is the ring
    s.font = ringFont_;
    s.unit = total.w / rows::kRingSize;
    s.size = s.unit * rows::kTotalCap / kCapOfSize;
    return s;
  }
  s.font = fontOf(total_, &s.size);
  const auto own = widgets::sizeOf(total_);
  if (own[0] > 0 && total.w > 0) s.scale = total.w / own[0];
  if (!(s.size >= 4 && s.size <= 400)) s.size = own[1] * 0.8f;
  // The text's own width says how large its characters are, unless the widget is wider than
  // its text.
  const float size = s.size * s.scale;
  s.unit = kCapOfSize * size / rows::kTotalCap;
  const float measured = total.w / std::max(1.0f, moneyWidth(formatMoney(amount_)));
  const float cap = measured * rows::kTotalCap / std::max(1.0f, size);
  if (cap > 0.58f && cap < 0.82f) s.unit = measured;
  return s;
}

// The nearest panel around the total that gives its children the whole area and already covers
// the place the rows go: adding to it moves nothing and cuts nothing off.
std::uintptr_t StashHud::panelFor(const Rect& area) const {
  std::uintptr_t p = anchor();
  for (int i = 0; i < 64 && (p = widgets::parentOf(p)) != 0; ++i)
    if (holdsRows(widgets::classOf(p, base_)) && boundsOf(p).contains(area)) return p;
  return 0;
}

bool StashHud::present() const {
  if (!ours_.panel || !ours_.shape || !holdsRows(widgets::classOf(ours_.panel, base_)) ||
      widgets::childNamed(ours_.panel, kShapeName) != ours_.shape)
    return false;
  for (std::uint32_t i = 0; i < rows::kKinds; ++i)
    if (widgets::childNamed(ours_.panel, kTextName + i) != ours_.texts[i]) return false;
  return true;
}

void StashHud::hide() {
  if (visible_ && present()) {
    fns_.setVisible(ptr(ours_.shape), 0);
    for (std::uintptr_t t : ours_.texts) fns_.setVisible(ptr(t), 0);
  }
  visible_ = false;
  rowVisible_ = {};
}

void StashHud::show(const rows::Settings& settings, std::uint64_t nowMs) {
  if (!anchor()) return;
  const bool fresh = matched_ || nowMs - amountMs_ <= kStaleMs;
  const rows::Layout l = rows::layout(values_, settings);
  if (!fresh || l.rows.empty() || (amount_ == 0) || !widgets::isShown(anchor())) return hide();
  const Rect total = boundsOf(anchor());
  if (total.w <= 0 || total.h <= 0) return;

  // While the total counts up its width is not that of the amount we know.
  if (matched_ || style_.unit <= 0) {
    const Style s = styleOf(total);
    // Rounding makes the measured size wobble by the odd percent: ignore that.
    if (style_.unit <= 0 || s.font != style_.font || std::abs(s.unit / style_.unit - 1) > 0.04f ||
        std::abs(s.size * s.scale / (style_.size * style_.scale) - 1) > 0.01f)
      style_ = s;
  }
  const float u = style_.unit;
  // The layout is from the middle of the total's right edge.
  const float x = total_ ? total.x + total.w : total.x + total.w / 2 - rows::kRingCentre * u;
  const float y = total.y + total.h / 2;
  const Rect box{x + l.left * u, y + l.top * u, (l.right - l.left) * u, (l.bottom - l.top) * u};

  if (!present()) {
    if (attachFailures_ >= kMaxAttachFailures) return;
    // Room for the longest amounts, not just today's.
    const float text = static_cast<float>(settings.textPercent) / 100;
    const Rect area{x + (l.textRight - moneyWidth("$9,999,999") * text) * u, box.y,
                    (l.right - l.textRight + moneyWidth("$9,999,999") * text) * u, box.h};
    const std::uintptr_t panel = panelFor(area);
    if (!panel || !attach(panel)) {
      attachFailures_ += panel != 0;
      if (!saidNoPanel_) {
        char b[160];
        std::snprintf(b, sizeof b, "no place for the rows: area %.0f,%.0f %.0fx%.0f, unit %.3f",
                      area.x, area.y, area.w, area.h, u);
        say(b);
        std::uintptr_t q = anchor();
        for (int i = 0; i < 24 && (q = widgets::parentOf(q)) != 0; ++i) {
          const Rect r = boundsOf(q);
          std::snprintf(b, sizeof b, "  in %s at %.0f,%.0f %.0fx%.0f",
                        widgets::describe(q, base_).c_str(), r.x, r.y, r.w, r.h);
          say(b);
        }
      }
      saidNoPanel_ = true;
      return;
    }
  }

  const Rect panel = boundsOf(ours_.panel);
  const auto panelSize = widgets::sizeOf(ours_.panel);
  if (panel.w <= 0 || panelSize[0] <= 0) return;
  const float k = panel.w / panelSize[0];  // root units to one of the panel's

  // Fades of the total and of what lies between it and our panel.
  float fade = 1;
  std::uintptr_t p = total_ ? total_ : widgets::parentOf(ring_);
  for (int i = 0; p && p != ours_.panel && i < 64; ++i, p = widgets::parentOf(p)) {
    if (!widgets::isShown(p)) return hide();
    fade *= static_cast<float>(widgets::opacityOf(p)) / 100;
  }
  const int opacity = static_cast<int>(std::lround(fade * 100));
  if (opacity != opacity_) {
    for (std::uintptr_t w : {ours_.shape, ours_.texts[0], ours_.texts[1], ours_.texts[2]}) {
      writeAt(w + widget::kOpacity, static_cast<std::int8_t>(opacity));
      fns_.markDirty(ptr(w), widget::kDirtyColour);
    }
    opacity_ = opacity;
  }

  const std::array<float, 2> boxSize{box.w / k, box.h / k};
  std::array<float, 2> now{};
  std::uint8_t onScreen = 0;
  readAt(ours_.shape + widget::kFixedSize, now);
  readAt(ours_.shape + widget::kShown, onScreen);
  const bool resized = now != boxSize;
  if (resized) {
    writeAt(ours_.shape + widget::kFixedSize, boxSize);
    fns_.invalidateLayout(ptr(ours_.shape));
  }
  // A repaint asked for while hidden never happened: ask again when it reappears.
  if (resized || !visible_ || (onScreen == 1 && shapeOnScreen_ != 1) || drawnUnit_ != u / k ||
      drawnValues_ != values_ || drawnSettings_ != settings) {
    fns_.setDrawing(rows::draw(l, settings, u / k));
    fns_.markDirty(ptr(ours_.shape), widget::kDirtyShape);
    drawnUnit_ = u / k;
    drawnValues_ = values_;
    drawnSettings_ = settings;
  }
  shapeOnScreen_ = onScreen;
  place(ours_.shape, {(box.x - panel.x) / k, (box.y - panel.y) / k, 0, 0}, kStart);

  const auto points = static_cast<std::int16_t>(std::clamp(
      std::lround(style_.size * style_.scale / k * static_cast<float>(settings.textPercent) / 100),
      4L, 400L));
  findBorder(nowMs);
  TextOutline border = border_;
  border.width = (borderSize_ > 0 ? border_.width / borderSize_ : kUsualBorder) * points *
                 static_cast<float>(settings.borderPercent) / 100;
  if (border != drawnBorder_) {
    fns_.setOutline(border);
    for (std::uintptr_t t : ours_.texts) fns_.markDirty(ptr(t), widget::kDirtyText | widget::kDirtyColour);
    drawnBorder_ = border;
  }
  std::array<bool, rows::kKinds> wanted{};
  for (const rows::Row& r : l.rows) {
    wanted[r.kind] = true;
    const std::uintptr_t w = ours_.texts[r.kind];
    const std::string text = formatMoney(values_[r.kind]);
    if (shownText_[r.kind] != text) {
      fns_.setText(ptr(w), text.c_str());
      shownText_[r.kind] = text;
    }
    std::int16_t had = 0;
    std::uint32_t font = 0;
    readAt(w + widget::kPointSize, had);
    readAt(w + widget::kFont, font);
    if (had != points || font != style_.font) {
      writeAt(w + widget::kPointSize, points);
      writeAt(w + widget::kFont, style_.font);
      fns_.markDirty(ptr(w), widget::kDirtyText);
      fns_.invalidateLayout(ptr(w));
    }
    float height = widgets::sizeOf(w)[1];
    if (height <= 0) height = static_cast<float>(points) * 1.2f;  // until it is laid out
    place(w, {0, (y + r.centreY * u - panel.y) / k - height / 2,
              panelSize[0] - (x + l.textRight * u - panel.x) / k, 0}, kEnd);
  }
  for (int i = 0; i < rows::kKinds; ++i)
    if (wanted[i] != rowVisible_[i]) fns_.setVisible(ptr(ours_.texts[i]), wanted[i] ? 1 : 0);
  rowVisible_ = wanted;
  if (!visible_) {
    fns_.setVisible(ptr(ours_.shape), 1);
    visible_ = true;
    shownMs_ = nowMs;
  }
}

bool StashHud::attach(std::uintptr_t panel) {
  Ours made{.panel = panel, .shape = widgets::childNamed(panel, kShapeName)};
  int found = made.shape != 0;
  for (std::uint32_t i = 0; i < rows::kKinds; ++i) {
    made.texts[i] = widgets::childNamed(panel, kTextName + i);
    found += made.texts[i] != 0;
  }
  if (found != 0 && found != 1 + rows::kKinds) return false;  // a failed attempt

  std::uint32_t count = 0;
  readAt(panel + widget::kChildCount, count);
  if (!found) {
    // Make room first and leave the old list allocated, so that nothing going through the list
    // right now is left with freed memory.
    std::uint32_t capacity = 0;
    std::uintptr_t children = 0;
    if (!readAt(panel + widget::kChildCapacity, capacity) ||
        !readAt(panel + widget::kChildren, children) || count > 4096 || capacity < count)
      return false;
    const std::uintptr_t like = total_ ? total_ : ammoText();
    std::uintptr_t heap = 0;
    fns_.heapEnter(&heap, 0);
    bool ok = capacity - count >= 1 + rows::kKinds;
    if (!ok) {
      const std::uint32_t bigger = count + 8;
      void* list = fns_.heapAlloc(8, bigger * 8ull);
      if (list && (count == 0 || safeCopy(list, ptr(children), count * 8ull)))
        ok = writeAt(panel + widget::kChildren, reinterpret_cast<std::uintptr_t>(list)) &&
             writeAt(panel + widget::kChildCapacity, bigger);
    }
    if (ok) {
      made.shape = reinterpret_cast<std::uintptr_t>(fns_.newShape());
      for (auto& t : made.texts) t = reinterpret_cast<std::uintptr_t>(fns_.newText());
      ok = made.shape && fns_.adoptShape(made.shape);
      for (std::uintptr_t t : made.texts) ok = ok && t && fns_.adoptText(t);
    }
    for (std::uint32_t i = 0; ok && i < 1 + rows::kKinds; ++i) {
      const std::uintptr_t w = i ? made.texts[i - 1] : made.shape;
      fns_.setVisible(ptr(w), 0);
      if (i == 0) {
        writeAt(w + widget::kNameHash, kShapeName);
        writeAt(w + widget::kSizeModes, std::array<std::uint32_t, 2>{0, 0});
      } else {
        writeAt(w + widget::kNameHash, kTextName + i - 1);
        // The look of the total. Fields that own memory are left alone.
        if (like) {
          copyField(w, like, widget::kLetterSpacing, 8);  // and line spacing
          copyField(w, like, widget::kTextScale, 4);
          copyField(w, like, widget::kTextModes, 7);
          copyField(w, like, widget::kTextMode2, 1);
        }
      }
      ok = fns_.insertChild(ptr(panel), ptr(w), 0xFFFFFFFF) != 0;
    }
    fns_.heapLeave(heap);
    if (!ok) return false;  // whatever got in stays hidden
  }
  ours_ = made;
  visible_ = false;
  rowVisible_ = {};
  shownText_ = {};
  opacity_ = -1;
  drawnUnit_ = 0;
  shapeOnScreen_ = 0;
  checked_ = false;
  paintsBefore_ = fns_.paintCount();
  char b[200];
  std::snprintf(b, sizeof b, "rows %s %s (%u children); total's font %08X size %.1f scale %.3f, unit %.3f",
                found ? "found again in" : "added to", widgets::describe(panel, base_).c_str(),
                count, style_.font, style_.size, style_.scale, style_.unit);
  say(b);
  return true;
}

void StashHud::place(std::uintptr_t w, const std::array<float, 4>& want, std::uint32_t hAlign) {
  const std::array<std::uint32_t, 2> corner{hAlign, kStart};
  std::array<float, 4> now{};
  std::array<std::uint32_t, 2> align{};
  if (!readAt(w + widget::kMargins, now) || !readAt(w + widget::kHAlign, align)) return;
  bool same = align == corner;
  for (int i = 0; i < 4; ++i) same = same && std::abs(now[i] - want[i]) < 0.1f;
  if (same) return;
  writeAt(w + widget::kMargins, want);
  writeAt(w + widget::kHAlign, corner);
  fns_.invalidateLayout(ptr(w));
}

// Says once in the log whether the rows really got drawn, and where.
void StashHud::check(std::uint64_t nowMs) {
  if (checked_ || !visible_ || nowMs - shownMs_ < kCheckMs) return;
  checked_ = true;
  std::string line = fns_.paintCount() != paintsBefore_ ? "rows on screen:" : "rows NOT painted:";
  auto add = [&](const char* what, std::uintptr_t w) {
    const Rect r = boundsOf(w);
    char b[120];
    std::snprintf(b, sizeof b, " %s %.1f,%.1f %.1fx%.1f%s;", what, r.x, r.y, r.w, r.h,
                  widgets::isShown(w) ? "" : " hidden");
    line += b;
  };
  add(total_ ? "total" : "ring", anchor());
  add("icons", ours_.shape);
  for (std::uintptr_t t : ours_.texts) add("text", t);
  say(line);
}
