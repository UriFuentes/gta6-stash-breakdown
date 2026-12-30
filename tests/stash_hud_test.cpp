#include <gtest/gtest.h>

#include "core/money.h"
#include "fake_loot.h"
#include "game/stash_hud.h"

namespace {

using Buf = std::vector<std::uint8_t>;
using widgets::Rect;
constexpr std::uintptr_t kBase = 0x7000000000;
constexpr std::uint32_t kCanvas = 0x0631A9A0;

std::uintptr_t u(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }
template <class T>
void put(std::uintptr_t w, std::size_t off, T v) { std::memcpy(reinterpret_cast<void*>(w + off), &v, sizeof v); }
template <class T>
T get(std::uintptr_t w, std::size_t off) { T v; std::memcpy(&v, reinterpret_cast<void*>(w + off), sizeof v); return v; }

struct Fake {
  std::deque<Buf> widgets;
  std::deque<std::vector<std::uintptr_t>> lists;
  std::map<std::uintptr_t, Rect> rects;
  std::map<std::uintptr_t, std::string> text;
  std::map<std::uintptr_t, int> relaid;
  std::uint32_t paints = 0;
  int heapDepth = 0, made = 0;
  bool canInsert = true;
  float fontSize = 30;
  std::uintptr_t styleOutline = 0;
  TextOutline outline{};
  int outlines = 0;
} g;

std::uintptr_t make(std::uint32_t cls, Rect r, float scale = 1, std::size_t size = 0x200) {
  const auto w = u(g.widgets.emplace_back(size).data());
  put(w, 0, kBase + cls);
  put(w, widget::kShown, std::uint8_t{1});
  put(w, widget::kOpacity, std::int8_t{100});
  put(w, widget::kSize, std::array{r.w / scale, r.h / scale});
  if (cls == rva::kTextVtable) put(w, widget::kString, std::uintptr_t{1});
  g.rects[w] = r;
  return w;
}
void addTo(std::uintptr_t panel, std::uintptr_t child) {
  const auto n = get<std::uint32_t>(panel, widget::kChildCount);
  auto& l = g.lists.emplace_back(n + 1);
  if (n) std::memcpy(l.data(), reinterpret_cast<void*>(get<std::uintptr_t>(panel, widget::kChildren)), n * 8ull);
  l[n] = child;
  put(panel, widget::kChildren, u(l.data()));
  put(panel, widget::kChildCount, n + 1);
  put(panel, widget::kChildCapacity, n + 1);
  put(child, widget::kParent, panel);
}

HudFns fakeFns() {
  return {[]() -> void* { ++g.made; return reinterpret_cast<void*>(make(rva::kShapeVtable, {})); },
          []() -> void* { ++g.made; return reinterpret_cast<void*>(make(rva::kTextVtable, {})); },
          [](void* panel, void* child, std::uint32_t) -> std::uint8_t {
            EXPECT_EQ(g.heapDepth, 1);
            const auto n = get<std::uint32_t>(u(panel), widget::kChildCount);
            if (!g.canInsert) return 0;
            EXPECT_LT(n, get<std::uint32_t>(u(panel), widget::kChildCapacity));
            put(get<std::uintptr_t>(u(panel), widget::kChildren), n * 8, u(child));
            put(u(panel), widget::kChildCount, n + 1);
            put(u(child), widget::kParent, u(panel));
            return 1;
          },
          [](void*, std::uint32_t f) { if (f == widget::kDirtyShape) ++g.paints; },
          [](void* w, std::uint8_t v) { put(u(w), widget::kVisible, v); },
          [](void* w, const char* t) { g.text[u(w)] = t; },
          [](void* w) { ++g.relaid[u(w)]; },
          [](void* saved, std::uint32_t) -> void* { ++g.heapDepth; put(u(saved), 0, std::uintptr_t{77}); return saved; },
          [](std::uintptr_t h) { --g.heapDepth; EXPECT_EQ(h, 77u); },
          [](std::uint64_t, std::uint64_t n) -> void* { return g.lists.emplace_back(n / 8).data(); },
          [](void* w, float* out) -> void* {
            const Rect r = g.rects[u(w)];
            out[0] = r.x, out[1] = r.y, out[2] = r.w, out[3] = r.h;
            return out;
          },
          [](void*, void* out) { put(u(out), 4, 0xF0F0u); put(u(out), 8, g.fontSize); },
          [](std::uintptr_t styles) { return styles ? g.styleOutline : 0; },
          [](std::uintptr_t) -> std::uint8_t { return 0x12; },
          [](std::uintptr_t brush, std::uint32_t* out) { *out = get<std::uint32_t>(brush, 0); },
          [](std::uintptr_t) { return true; },
          [](std::uintptr_t) { return true; },
          [](Drawing) {},
          [](const TextOutline& o) { g.outline = o; ++g.outlines; },
          [] { return g.paints; }};
}

// root > overlay > canvas > { ring, total }, everything drawn at `scale`.
struct Tree {
  float scale;
  std::uintptr_t root, overlay, canvas, ring, total;
  explicit Tree(float k = 1) : scale(k) {
    root = make(rva::kPanelVtable, {0, 0, 1920, 1080}, k);
    overlay = make(rva::kPanelVtable, {1500, 40, 400, 300}, k);
    canvas = make(kCanvas, {1600, 50, 290, 60}, k);
    ring = make(rva::kRingVtable, {1840, 50, 44, 44}, k);
    total = make(rva::kTextVtable, {1700, 58, 105, 30}, k, 0x1E8);
    addTo(root, overlay);
    addTo(overlay, canvas);
    addTo(canvas, ring);
    addTo(canvas, total);
    g.fontSize = 34 / k;
  }
};

class Hud : public ::testing::Test {
 protected:
  Hud() {
    g = {};
    bag = loot.add(0, 0xBBB);
    loot.add(bag, 1, FakeLoot::kDrugs, 100, 12);
    loot.add(bag, 3, FakeLoot::kJewels, 3000);
    loot.add(bag, 4, FakeLoot::kCash, 1, 540);
    hud.emplace(fakeFns(), LootReader(loot.fns()), texts, kBase,
                [this](const std::string& s) { log += s + "\n"; });
  }
  void frames(int n) {
    for (int i = 0; i < n; ++i) {
      hud->tick(settings, now += 16);
      // The game lays out our widgets and draws what is visible.
      for (auto& w : g.widgets) {
        const auto p = u(w.data());
        const auto name = get<std::uint32_t>(p, widget::kNameHash);
        if (name == 0x53424401) put(p, widget::kSize, get<std::array<float, 2>>(p, widget::kFixedSize));
        else if (name >= 0x53424402 && name <= 0x53424404) {
          const float h = get<std::int16_t>(p, widget::kPointSize) * 1.2f;
          put(p, widget::kSize, std::array{h * 0.5f * g.text[p].size(), h});
        } else continue;
        put(p, widget::kShown, get<std::uint8_t>(p, widget::kVisible));
      }
    }
  }
  std::uintptr_t row(const std::string& t) const {
    for (auto& [w, s] : g.text)
      if (s == t && get<std::uint8_t>(w, widget::kVisible)) return w;
    return 0;
  }
  bool any() const {
    for (auto& [w, s] : g.text)
      if (get<std::uint8_t>(w, widget::kVisible)) return true;
    return false;
  }

  FakeLoot loot;
  std::uint64_t bag = 0;
  MoneyTexts texts;
  rows::Settings settings;
  std::optional<StashHud> hud;
  std::uint64_t now = 100000;
  std::string log;
};

}  // namespace

TEST_F(Hud, ShowsTheThreeRowsUnderTheTotal) {
  for (const float k : {1.0f, 0.5f, 2.0f}) {
    SCOPED_TRACE(k);
    g = {};
    hud.emplace(fakeFns(), LootReader(loot.fns()), texts, kBase, nullptr);
    Tree t(k);
    const Buf total0(g.widgets[4]), canvas0(g.widgets[2]);
    texts.note(t.total, "$4,740");
    frames(30);
    const auto a = row("$1,200"), b = row("$3,000"), c = row("$540");
    ASSERT_TRUE(a && b && c);
    EXPECT_EQ(get<std::uintptr_t>(a, widget::kParent), t.overlay);
    // Below the total, in order, evenly spaced, all ending at the same x.
    auto mid = [&](std::uintptr_t w) {
      return 40 + k * (get<float>(w, widget::kMargins + 4) + get<float>(w, widget::kSize + 4) / 2);
    };
    EXPECT_GT(mid(a), 58 + 30);
    EXPECT_LT(mid(a), mid(b));
    EXPECT_NEAR(mid(c) - mid(b), mid(b) - mid(a), 0.3);
    const float right = 1900 - k * get<float>(a, widget::kMargins + 8);
    EXPECT_NEAR(right, 1900 - k * get<float>(c, widget::kMargins + 8), 0.01);
    EXPECT_NEAR(right, 1805, 0.5);
    EXPECT_EQ(get<std::uint32_t>(a, widget::kHAlign), 2u);
    // 70% of the total's own size, whatever the panel's scale.
    EXPECT_NEAR(get<std::int16_t>(a, widget::kPointSize) * k, 34 * 0.70, 0.5 * k + 0.01);
    EXPECT_EQ(get<std::uint32_t>(a, widget::kFont), 0xF0F0u);
    // The game's widgets are as they were.
    EXPECT_EQ(g.widgets[4], total0);
    EXPECT_EQ(g.widgets[2], canvas0);
    EXPECT_EQ(g.heapDepth, 0);
    // Nothing is touched while nothing changes.
    const auto relaid = g.relaid;
    const auto paints = g.paints;
    frames(60);
    EXPECT_EQ(g.relaid, relaid);
    EXPECT_EQ(g.paints, paints);
    EXPECT_EQ(g.made, 4);
  }
}

TEST_F(Hud, FollowsNewLootAndHidesZeroRows) {
  Tree t;
  texts.note(t.total, "$4,740");
  frames(30);
  loot.children[bag].erase(loot.children[bag].begin() + 1);  // jewelry sold
  texts.note(t.total, "$1,740");
  frames(30);
  EXPECT_TRUE(row("$1,200"));
  EXPECT_TRUE(row("$540"));
  EXPECT_FALSE(row("$3,000"));
  settings.hideZero = false;
  frames(2);
  EXPECT_TRUE(row("$0"));
  EXPECT_EQ(g.made, 4);
  // An empty bag has no rows.
  texts.note(t.total, "$0");
  frames(2);
  EXPECT_FALSE(any());
}

TEST_F(Hud, NeverShowsPartsThatDoNotAddUp) {
  Tree t;
  texts.note(t.total, "$4,740");
  frames(30);
  texts.note(t.total, "$9,999");
  frames(30);
  EXPECT_TRUE(any());  // counting up: the old rows may stay a moment
  frames(200);
  EXPECT_FALSE(any());
  EXPECT_NE(log.find("nothing carried is worth $9,999"), std::string::npos);
  texts.note(t.total, "$4,740");
  frames(20);
  EXPECT_TRUE(any());
}

TEST_F(Hud, IgnoresTheSameAmountInAShop) {
  Tree t;
  // Left side of the screen and no ring beside it.
  const auto page = make(rva::kPanelVtable, {0, 0, 900, 1080}), price = make(rva::kTextVtable, {200, 58, 105, 30});
  addTo(t.root, page);
  const auto inner = make(rva::kPanelVtable, {0, 0, 900, 1080}), inner2 = make(rva::kPanelVtable, {0, 0, 900, 1080});
  addTo(page, inner);
  addTo(inner, inner2);
  addTo(inner2, price);
  texts.note(price, "$4,740");
  frames(60);
  EXPECT_EQ(g.made, 0);
  texts.note(t.total, "$4,740");
  frames(30);
  EXPECT_TRUE(any());
}

TEST_F(Hud, FollowsVisibilityFadeAndSettings) {
  Tree t;
  texts.note(t.total, "$4,740");
  frames(30);
  const auto a = row("$1,200");
  put(t.canvas, widget::kOpacity, std::int8_t{50});
  frames(2);
  EXPECT_EQ(get<std::int8_t>(a, widget::kOpacity), 50);
  put(t.total, widget::kShown, std::uint8_t{0});
  frames(2);
  EXPECT_FALSE(any());
  put(t.total, widget::kShown, std::uint8_t{1});
  frames(2);
  EXPECT_TRUE(any());
  put(t.canvas, widget::kShown, std::uint8_t{0});  // something around it is hidden
  frames(2);
  EXPECT_FALSE(any());
  put(t.canvas, widget::kShown, std::uint8_t{1});
  frames(2);
  EXPECT_TRUE(any());
  const auto size = get<std::int16_t>(a, widget::kPointSize);
  settings.textPercent = 100;
  frames(2);
  EXPECT_GT(get<std::int16_t>(a, widget::kPointSize), size);
}

TEST_F(Hud, SurvivesTheHudBeingRebuilt) {
  Tree t;
  texts.note(t.total, "$4,740");
  frames(30);
  texts.forget(t.total);  // the total's widget is destroyed
  frames(2);
  EXPECT_FALSE(any());
  Tree again;
  texts.note(again.total, "$4,740");
  frames(30);
  EXPECT_TRUE(any());
  EXPECT_EQ(g.made, 8);
  put(again.overlay, 0, std::uintptr_t{0});  // and now even our panel
  put(again.total, 0, std::uintptr_t{0});
  frames(5);
}

TEST_F(Hud, FindsATotalInsideAControl) {
  // Not a panel: a control with one child, and no list of them.
  Tree t;
  const auto control = make(0x06310000, {1700, 58, 105, 30});
  addTo(t.canvas, control);
  const auto total = make(rva::kTextVtable, {1700, 58, 105, 30});
  put(control, widget::kContent + 8, total);
  put(total, widget::kParent, control);
  texts.note(total, "<C>$4,740</C>");
  frames(30);
  EXPECT_TRUE(row("$1,200"));
}

TEST_F(Hud, SaysWhyAnAmountIsSkipped) {
  Tree t;
  put(t.total, widget::kShown, std::uint8_t{0});
  texts.note(t.total, "$4,740");
  frames(30);
  EXPECT_NE(log.find("skipped $4,740: not on screen"), std::string::npos);
  EXPECT_EQ(log.find("skipped"), log.rfind("skipped"));  // once
  put(t.total, widget::kShown, std::uint8_t{1});
  frames(30);
  EXPECT_TRUE(any());
}

TEST_F(Hud, GivesUpQuietlyWhenItCannotAdd) {
  Tree t;
  g.canInsert = false;
  texts.note(t.total, "$4,740");
  frames(200);
  EXPECT_FALSE(any());
  EXPECT_EQ(g.heapDepth, 0);
  EXPECT_LE(g.made, 12);  // not again and again
}

TEST_F(Hud, FindsATotalThatIsALabelWithANumber) {
  Tree t;
  put(t.total, widget::kString, std::uintptr_t{0});
  put(t.total, widget::kLabel, 0x1234u);
  texts.note(t.total, "$4,740");
  frames(30);
  EXPECT_TRUE(row("$1,200"));
  EXPECT_NE(log.find("stash bag total found, label 00001234"), std::string::npos);
}

TEST_F(Hud, TakesACounterElsewhereOnTheRightOnlyIfItStays) {
  Tree t;
  auto counter = [&](std::uint32_t cls) {
    const auto a = make(rva::kPanelVtable, {0, 0, 1920, 1080}), b = make(cls, {0, 0, 1920, 1080}),
               c = make(rva::kPanelVtable, {0, 0, 1920, 1080}), d = make(rva::kPanelVtable, {0, 0, 1920, 1080}),
               text = make(rva::kTextVtable, {1700, 758, 105, 30}, 1, 0x1E8);
    addTo(t.root, a), addTo(a, b), addTo(b, c), addTo(c, d), addTo(d, text);
    return text;
  };
  const auto price = counter(0x06311FE0), total = counter(rva::kPanelVtable);
  texts.note(price, "$4,740");
  frames(400);
  EXPECT_EQ(g.made, 0);  // in a list
  texts.note(total, "$4,740");
  frames(60);
  EXPECT_EQ(g.made, 0);
  frames(200);
  EXPECT_TRUE(row("$1,200"));
}

TEST_F(Hud, NeverTakesItsOwnRowForTheTotal) {
  loot.children[bag].resize(1);  // one category: its row equals the total
  Tree t;
  texts.note(t.total, "$1,200");
  frames(30);
  const auto own = row("$1,200");
  ASSERT_TRUE(own);
  put(own, widget::kString, std::uintptr_t{1});
  texts.note(own, "$1,200");
  texts.note(t.total, "gone");
  put(own, widget::kShown, std::uint8_t{1});
  log.clear();
  hud->tick(settings, now += 16);
  put(own, widget::kShown, std::uint8_t{1});
  hud->tick(settings, now += 300);
  EXPECT_EQ(log.find("total found"), std::string::npos);
}

// The HUD as the log of a test in the game showed it, with the sizes it had:
// layer > safe area > column > { ammo, money rows > the bag's row > ring }.
struct RingTree {
  std::uintptr_t layer, area, column, ammo, money, row, inner, icon, ring;
  RingTree() {
    layer = named(rva::kLayerVtable, 0x5D7D553F, {0, 0, 3840, 2160});
    const auto root = named(0x06310BD0, 0x99DEB9C4, {0, 0, 3840, 2160});
    area = named(0x061A16D0, 0x8A596BB3, {0, 0, 3840, 2160});
    column = named(kCanvas, 0xB4B505DD, {2880, 100, 864, 480});
    ammo = named(rva::kTextVtable, hud::kAmmoTexts[0], {0, 0, 0, 0});  // no weapon in hand
    put(ammo, widget::kShown, std::uint8_t{0});
    money = named(kCanvas, 0x269B1B54, {2988, 290, 756, 76});
    row = named(rva::kPanelVtable, hud::kBagRing[3], {2988, 290, 756, 76});
    inner = named(kCanvas, hud::kBagRing[2], {2988, 290, 756, 76});
    icon = named(rva::kPanelVtable, hud::kBagRing[1], {3676, 294, 68, 68});
    ring = named(rva::kRingVtable, hud::kBagRing[0], {3676, 294, 68, 68});
    addTo(root, layer), addTo(layer, area), addTo(area, column), addTo(column, ammo);
    addTo(column, money), addTo(money, row), addTo(row, inner), addTo(inner, icon), addTo(icon, ring);
  }
  static std::uintptr_t named(std::uint32_t cls, std::uint32_t name, Rect r) {
    const auto w = make(cls, r);
    put(w, widget::kNameHash, name);
    return w;
  }
};

class HudByRing : public Hud {
 protected:
  HudByRing() {
    loot.children[bag].clear();
    held = loot.add(bag, carried::kContainer);
    carriedBag = loot.add(held, 0xCCC);
    loot.add(carriedBag, 1, FakeLoot::kDrugs, 100, 12);
    loot.add(carriedBag, 3, FakeLoot::kJewels, 3000);
    loot.add(carriedBag, 4, FakeLoot::kCash, 1, 540);
    const auto home = loot.add(bag, 0xDDD, 0, 0, 1, 0x1142580E);
    loot.add(home, 5, FakeLoot::kDrugs, 16800);
  }
  std::uint64_t held = 0, carriedBag = 0;
};

TEST_F(HudByRing, ShowsWhatIsCarriedUnderTheRing) {
  RingTree t;
  const Buf ring0(g.widgets[9]), ammo0(g.widgets[4]);
  hud->offerRing(t.ring);
  frames(200);
  const auto a = row("$1,200"), b = row("$3,000"), c = row("$540");
  ASSERT_TRUE(a && b && c) << log;
  EXPECT_FALSE(row("$16,800"));
  EXPECT_EQ(get<std::uintptr_t>(a, widget::kParent), t.layer);
  EXPECT_EQ(get<std::uint32_t>(a, widget::kFont), 0xF0F0u);  // the ammo's
  auto mid = [&](std::uintptr_t w) {
    return get<float>(w, widget::kMargins + 4) + get<float>(w, widget::kSize + 4) / 2;
  };
  EXPECT_GT(mid(a), 294 + 68);  // under the ring
  EXPECT_LT(mid(a), mid(b));
  EXPECT_LT(mid(b), mid(c));
  EXPECT_LT(mid(c), 294 + 68 + 250);
  const float right = 3840 - get<float>(a, widget::kMargins + 8);
  EXPECT_LT(right, 3710);
  EXPECT_GT(right, 3600);
  // The icons' middle is the ring's.
  const auto icons = widgets::childNamed(t.layer, 0x53424401);
  ASSERT_TRUE(icons);
  EXPECT_NEAR(get<float>(icons, widget::kMargins) + get<float>(icons, widget::kFixedSize) / 2, 3710, 0.5);
  // 70% of a text whose capitals are 27.1 where the ring is 44.4.
  EXPECT_NEAR(get<std::int16_t>(a, widget::kPointSize), 0.70 * 68 / 44.4 * 27.1 / 0.7, 1);
  EXPECT_EQ(g.widgets[9], ring0);
  EXPECT_EQ(g.widgets[4], ammo0);
  EXPECT_EQ(g.heapDepth, 0);
  EXPECT_NE(log.find("carried $4,740 = narcotics $1,200"), std::string::npos) << log;
  EXPECT_NE(log.find("places with goods:"), std::string::npos);
  EXPECT_NE(log.find("rows on screen: ring"), std::string::npos) << log;
  const auto relaid = g.relaid;
  frames(60);
  EXPECT_EQ(g.relaid, relaid);
  EXPECT_EQ(g.made, 4);
}

TEST_F(HudByRing, GivesTheAmountsTheAmmosBorder) {
  RingTree t;
  g.fontSize = 64;
  Buf brush(8), line(0x20);
  put(u(brush.data()), 0, 0xFF0C0B0Au);  // red lowest
  put(u(line.data()), outline::kBrush, u(brush.data()));
  put(u(line.data()), outline::kWidth, 6.0f);
  put(u(line.data()), outline::kMiter, 2.0f);
  hud->offerRing(t.ring);
  frames(30);
  const float points = get<std::int16_t>(row("$1,200"), widget::kPointSize);
  EXPECT_GT(g.outline.width, 1);  // a black one until the game's is known
  EXPECT_EQ(g.outline.argb, 0xFF000000u);
  put(t.ammo, widget::kStyles, std::uintptr_t{1});  // from the style
  g.styleOutline = u(line.data());
  frames(80);
  EXPECT_NEAR(g.outline.width, 6 * points / 64, 0.01) << log;
  EXPECT_EQ(g.outline.argb, 0xFF0A0B0Cu);
  EXPECT_EQ(g.outline.flags, 0x12u);
  EXPECT_EQ(g.outline.miter, 2);
  EXPECT_NE(log.find("border like the game's: 6.00"), std::string::npos) << log;
  const int before = g.outlines;
  frames(100);
  EXPECT_EQ(g.outlines, before);
  settings.borderPercent = 50;
  frames(2);
  EXPECT_NEAR(g.outline.width, 3 * points / 64, 0.01);
  settings.borderPercent = 0;
  frames(2);
  EXPECT_EQ(g.outline.width, 0);
}

TEST_F(HudByRing, TheTextsOwnBorderGoesBeforeItsStyles) {
  RingTree t;
  Buf brush(8), line(0x20);
  put(u(brush.data()), 0, 0xFF000000u);
  put(u(line.data()), outline::kBrush, u(brush.data()));
  put(u(line.data()), outline::kWidth, 3.0f);
  put(t.ammo, widget::kOutline, u(line.data()));
  hud->offerRing(t.ring);
  frames(30);
  EXPECT_NE(log.find("border like the game's: 3.00"), std::string::npos) << log;
}

TEST_F(HudByRing, FollowsTheRingAndTheBags) {
  RingTree t;
  hud->offerRing(t.ring);
  frames(30);
  EXPECT_TRUE(row("$3,000"));
  loot.children[carriedBag].erase(loot.children[carriedBag].begin() + 1);
  frames(60);
  EXPECT_FALSE(row("$3,000"));
  EXPECT_TRUE(row("$540"));
  put(t.ring, widget::kShown, std::uint8_t{0});  // the HUD hides the row
  frames(2);
  EXPECT_FALSE(any());
  put(t.ring, widget::kShown, std::uint8_t{1});
  frames(3);
  EXPECT_TRUE(any());
  loot.children[carriedBag].clear();  // everything put away
  frames(60);
  EXPECT_FALSE(any());
}

TEST_F(HudByRing, AddsUpTwoBagsAndClearsWhenBothAreStowed) {
  RingTree t;
  const auto trunk = loot.add(bag, 0xFD5F2FCB, 0, 0, 1, 0xA772847C);
  loot.add(loot.add(trunk, 0xEEE), 6, FakeLoot::kDrugs, 4800);
  hud->offerRing(t.ring);
  frames(60);
  EXPECT_TRUE(row("$1,200"));
  EXPECT_FALSE(row("$4,800"));
  loot.move(trunk, 0, held);  // the second bag
  frames(60);
  EXPECT_TRUE(row("$6,000")) << log;
  EXPECT_TRUE(row("$3,000"));
  loot.move(held, 0, trunk);
  frames(60);
  EXPECT_TRUE(row("$4,800"));
  EXPECT_FALSE(row("$3,000"));
  loot.move(held, 0, trunk);  // the game now shows $0, with the ring still there
  frames(60);
  EXPECT_FALSE(any());
  loot.move(trunk, 0, held);
  frames(60);
  EXPECT_TRUE(row("$1,200"));
  EXPECT_EQ(g.made, 4);
}

TEST_F(HudByRing, StopsWhenTheRingIsTakenDownAndFindsTheNext) {
  RingTree t;
  hud->offerRing(t.ring);
  frames(30);
  EXPECT_TRUE(any());
  put(t.money, widget::kChildCount, 0u);  // the row is taken out
  frames(2);
  EXPECT_FALSE(any());
  EXPECT_FALSE(hud->found());
  put(t.money, widget::kChildCount, 1u);
  hud->offerRing(t.ring);
  frames(30);
  EXPECT_TRUE(any());
  EXPECT_EQ(g.made, 4);  // the same widgets again
}

TEST_F(HudByRing, GoesBeforeAnAmountThatHappensToMatch) {
  RingTree t;
  const auto other = make(rva::kTextVtable, {3480, 300, 180, 56});
  addTo(t.inner, other);
  texts.note(other, "$16,800");  // what is at home
  frames(30);
  EXPECT_TRUE(row("$16,800")) << log;
  hud->offerRing(t.ring);
  frames(30);
  EXPECT_FALSE(row("$16,800"));
  EXPECT_TRUE(row("$1,200"));
}
