#pragma once
#include <array>
#include <cstdint>

// GTA VI Series X 1.0.2.1. RVAs relative to the image base. Every function was read in a
// decompile of this build.
namespace rva {

using Bytes16 = std::array<std::uint8_t, 16>;
struct Fn {
  std::uint32_t rva;
  Bytes16 bytes;  // expected at the entry
};

// Hooked. UI text that comes from data as a plain string ends up here.
inline constexpr Fn kSetText{0x00B84D20, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE,
                                          0xE8, 0x23, 0x03, 0x00, 0x00, 0x84, 0xC0, 0x74}};

// Hooked. (text widget): the text of its label with the numbers and names filled in, or null.
// The other way to fill a text: a label's name and its arguments. Runs whenever either changes
// and at every layout. Called only from 0x00B853B0, which WardrobeNames hooks.
inline constexpr Fn kLabelText{0x00B85690, {0x8B, 0x91, 0x98, 0x01, 0x00, 0x00, 0x85, 0xD2,
                                            0x74, 0x0F, 0x48, 0x81, 0xC1, 0xA0, 0x01, 0x00}};

// Hooked. The text class's destructor: from here on the widget is gone.
inline constexpr Fn kDestroyText{0x022B73E0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D,
                                              0x05, 0xA3, 0xB8, 0xEE, 0x03, 0x4C, 0x8D, 0x05}};

// Called. Widgets, the way the game makes and attaches its own.
inline constexpr Fn kSetVisible{0x00B844A0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x38, 0x91, 0x54,
                                             0x01, 0x00, 0x00, 0x75, 0x06, 0x48, 0x83, 0xC4}};
inline constexpr Fn kInvalidateLayout{0x00CDCEB0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE,
                                                   0x48, 0x8B, 0x49, 0x70, 0xBA, 0x00, 0x0A, 0x00}};
inline constexpr Fn kNewShape{0x00FDE7D0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xB9, 0x78, 0x01,
                                           0x00, 0x00, 0xBA, 0x08, 0x00, 0x00, 0x00, 0xE8}};
inline constexpr Fn kNewText{0x016431F0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xB9, 0xE8, 0x01,
                                          0x00, 0x00, 0xBA, 0x08, 0x00, 0x00, 0x00, 0xE8}};
inline constexpr Fn kInsertChild{0x01998580, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                              0x48, 0x83, 0xEC, 0x48, 0x44, 0x89, 0xC3, 0x44}};
inline constexpr Fn kMarkDirty{0x0076C100, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B,
                                            0x81, 0x4C, 0x01, 0x00, 0x00, 0x48, 0x89, 0xCE}};
inline constexpr Fn kHeapEnter{0x04FC9930, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B,
                                            0x05, 0xEF, 0xF1, 0xE3, 0x01, 0x65, 0x4C, 0x8B}};
inline constexpr Fn kHeapLeave{0x04FD9D80, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x05, 0xA1,
                                            0xED, 0xE2, 0x01, 0x65, 0x48, 0x8B, 0x14, 0x25}};
inline constexpr Fn kHeapAlloc{0x04D9C140, {0x48, 0x89, 0xC8, 0x48, 0x89, 0xD1, 0x48, 0x89,
                                            0xC2, 0xE9, 0x12, 0x00, 0x00, 0x00, 0xCC, 0xCC}};
// (widget, float[4] out): x, y, width, height on the UI root's scale.
inline constexpr Fn kBounds{0x00591260, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48,
                                         0x89, 0xCF, 0x48, 0x8B, 0x49, 0x70, 0x48, 0x8D}};
// (text widget, out): the font and size after its style is applied.
inline constexpr Fn kResolveFont{0x010DBAA0, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                              0x28, 0xC7, 0x42, 0x28, 0x00, 0x00, 0x00, 0x00}};
// Painting.
inline constexpr Fn kWidgetRender{0x00591980, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x81,
                                               0x4C, 0x01, 0x00, 0x00, 0x48, 0x89, 0xD6, 0x48}};
inline constexpr Fn kShapeRender{0x016D59F0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89,
                                              0xD6, 0x48, 0x89, 0xCF, 0xE8, 0x7F, 0xBF, 0xEB}};
inline constexpr Fn kTextRender{0x01727B20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x80,
                                             0xB9, 0xDF, 0x01, 0x00, 0x00, 0x00, 0x8B, 0x81}};
// (node, ARGB)
inline constexpr Fn kSetNodeColour{0x00591A40, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x89, 0xD6,
                                                0x48, 0x89, 0xCF, 0xE8, 0xA0, 0xBC, 0xD7, 0x04}};
inline constexpr Fn kNodeValid{0x0530D6F0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89,
                                            0xCE, 0x48, 0x8B, 0x49, 0x08, 0x48, 0x8D, 0x54}};
// (node, property name, value, set even if unchanged): how the game sets a text's outline.
inline constexpr Fn kSetNumber{0x005949F0, {0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00,
                                            0x00, 0x00, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x70}};
// (a text's style list): the outline in it, or null. Used where the text has none of its own.
inline constexpr Fn kStyleOutline{0x057BA680, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89,
                                               0xCE, 0xE8, 0x02, 0xEA, 0xAD, 0xFA, 0x84, 0xC0}};
// (outline): its corner and end settings as the text property has them.
inline constexpr Fn kOutlineFlags{0x010DB7F0, {0x0F, 0xB6, 0x41, 0x1B, 0x0F, 0xB6, 0x51, 0x18,
                                               0x83, 0xFA, 0x03, 0x74, 0x33, 0x83, 0xFA, 0x02}};
// (brush, out): its colour, red in the lowest byte.
inline constexpr Fn kBrushColour{0x057BA6C0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xC7, 0x02, 0xFF,
                                              0xFF, 0xFF, 0xFF, 0x48, 0x85, 0xC9, 0x74, 0x20}};
inline constexpr Fn kReserveBytes{0x05EA8AE0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x39,
                                               0x51, 0x10, 0x74, 0x32, 0x48, 0x89, 0xD7, 0x48}};
inline constexpr Fn kGrowFills{0x0025EA80, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                            0x83, 0xEC, 0x30, 0x4C, 0x8B, 0x71, 0x08, 0x4C}};
inline constexpr Fn kGrowStrokes{0x016D6920, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48,
                                              0x8B, 0x41, 0x08, 0x4C, 0x29, 0xC0, 0x77, 0x7B}};
inline constexpr Fn kSetNodePath{0x00598D50, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48,
                                              0x89, 0xD7, 0x48, 0x89, 0xCE, 0xE8, 0x8E, 0x49}};
// Loot. The same steps the game takes at 0x018D6930 to work out what loot is worth.
inline constexpr Fn kPlayerInventory{0x02EDE700, {0x48, 0x8B, 0x05, 0x31, 0x87, 0xC7, 0x07, 0x48,
                                                  0x85, 0xC0, 0x74, 0x0B, 0x8B, 0x88, 0x9C, 0x00}};
// (container map, container id): its items, or null.
inline constexpr Fn kChildrenOf{0x05416470, {0x48, 0x83, 0x3A, 0x00, 0x74, 0x18, 0x48, 0x83,
                                             0x7A, 0x08, 0x00, 0x49, 0x89, 0xD0, 0x74, 0x0E}};
// The object that holds the rules saying which buyer an item belongs to.
inline constexpr Fn kLootConfig{0x00203E00, {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x0D, 0x8D,
                                             0xF1, 0x71, 0x0A, 0x48, 0x8B, 0x01, 0xFF, 0x50}};
// (rules, count, u32 out, item info, transaction or null)
inline constexpr Fn kClassify{0x018D6D50, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                           0x83, 0xEC, 0x20, 0x4C, 0x89, 0xC6, 0x66, 0x85}};
// (price list, count, shop): price record or null.
inline constexpr Fn kPriceFor{0x03339930, {0x66, 0x85, 0xD2, 0x74, 0x14, 0x48, 0x89, 0xC8,
                                           0x0F, 0xB7, 0xCA, 0x44, 0x39, 0x00, 0x74, 0x0B}};
// (price record, quantity): dollars.
inline constexpr Fn kPriceValue{0x02EE39D0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57,
                                             0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x59, 0x04}};

inline constexpr std::array kAll{
    kSetText, kLabelText, kDestroyText, kSetVisible, kInvalidateLayout, kNewShape, kNewText, kInsertChild, kMarkDirty,
    kHeapEnter, kHeapLeave, kHeapAlloc, kBounds, kResolveFont, kWidgetRender, kShapeRender,
    kTextRender, kSetNodeColour, kSetNumber, kStyleOutline, kOutlineFlags, kBrushColour, kNodeValid, kReserveBytes, kGrowFills, kGrowStrokes,
    kSetNodePath, kPlayerInventory, kChildrenOf, kLootConfig, kClassify, kPriceFor, kPriceValue};

// The minimap's per-frame update, on the UI thread. Its class table entry is replaced and the
// function itself left alone, because the Speedometer mod hooks that.
inline constexpr std::uint32_t kMinimapTickEntry = 0x0619EC68;
inline constexpr std::uint32_t kMinimapTick = 0x00B83EC0;

// Data.
inline constexpr std::uint32_t kShapeAllocator = 0x0ABCC310;  // ptr; virtual at +0x50 allocates
inline constexpr std::uint32_t kLootConfigOwner = 0x0A922F98;  // ptr
inline constexpr std::uint32_t kPrices = 0x0ABB9AA8;           // ptr to the price table
inline constexpr std::uint32_t kShopBills = 0x0856BD98;        // u32 shop names, set by scripts
inline constexpr std::uint32_t kShopNarcotics = 0x0856BD9C;
inline constexpr std::uint32_t kShopJewelry = 0x0856BDA0;

// Class tables.
inline constexpr std::uint32_t kShapeVtable = 0x061A7660;
inline constexpr std::uint32_t kTextVtable = 0x061A2C90;
inline constexpr std::uint32_t kPagedTextVtable = 0x061A38E0;  // a text that turns pages
inline constexpr std::uint32_t kRingVtable = 0x0619D220;   // a progress ring
inline constexpr std::uint32_t kPanelVtable = 0x06310470;  // children share the whole area
// The layer a whole screen of HUD sits in. Lays its children out with the panel's own functions.
inline constexpr std::uint32_t kLayerVtable = 0x0619F590;
inline constexpr std::uint32_t kPathVtable = 0x0663EF50;

}  // namespace rva

// Names in the HUD, as the log of a test showed them: innermost first, the green ring of the
// stash bag's row up to that row. Other money rows differ in the last two. The number in this
// row is the UI value "_lootBagValueCurrent", drawn by a Flash counter and not a text widget.
namespace hud {
inline constexpr std::array<std::uint32_t, 4> kBagRing{0x2487CF10, 0x1370A1B5, 0xC1E9307D,
                                                       0xAE96F6B7};
inline constexpr int kColumnAbove = 2;  // from the row to the column that has the ammo too
inline constexpr std::array<std::uint32_t, 2> kAmmoTexts{0x337EF9BF, 0x036E9394};
}  // namespace hud

namespace widget {
inline constexpr std::uint32_t kMargins = 0x30;  // float left, top, right, bottom
inline constexpr std::uint32_t kFixedSize = 0x48;  // float w, h; used where the mode is 0
inline constexpr std::uint32_t kSizeModes = 0x58;  // u32 for w, h: 0 fixed, 2 to fit
inline constexpr std::uint32_t kHAlign = 0x60;
inline constexpr std::uint32_t kVAlign = 0x64;
inline constexpr std::uint32_t kParent = 0x70;
inline constexpr std::uint32_t kSize = 0x118;     // float w, h
inline constexpr std::uint32_t kNameHash = 0x134;
inline constexpr std::uint32_t kColour = 0x140;  // name hash
inline constexpr std::uint32_t kDirty = 0x14C;   // u32
inline constexpr std::uint32_t kDirtyColour = 0x10;
inline constexpr std::uint32_t kDirtyShape = 0x200;
inline constexpr std::uint32_t kDirtyText = 0x600;
inline constexpr std::uint32_t kFlag153 = 0x153;
inline constexpr std::uint32_t kVisible = 0x154;
inline constexpr std::uint32_t kShown = 0x155;  // visible, and so are its parents
inline constexpr std::uint32_t kOpacity = 0x157;  // i8 percent, below 0 = from the style
inline constexpr std::uint32_t kChildCapacity = 0x168;
inline constexpr std::uint32_t kChildCount = 0x16C;
inline constexpr std::uint32_t kChildren = 0x170;
// Text widgets.
inline constexpr std::uint32_t kFill = 0x168;  // shapes: two brush pointers
inline constexpr std::uint32_t kContent = 0x158;  // controls keep their one child from here on
inline constexpr std::uint32_t kString = 0x190;   // texts: char*
inline constexpr std::uint32_t kLabel = 0x198;    // name hash; used when there is no string
inline constexpr std::uint32_t kLetterSpacing = 0x160;
inline constexpr std::uint32_t kLineSpacing = 0x164;
inline constexpr std::uint32_t kStyles = 0x88;   // ptr to the style list
inline constexpr std::uint32_t kFont = 0x1A8;  // name hash
inline constexpr std::uint32_t kOutline = 0x1B8;  // ptr, owned; null = the style's
inline constexpr std::uint32_t kTextScale = 0x1C8;  // float
inline constexpr std::uint32_t kTextModes = 0x1CC;  // seven one-byte settings
inline constexpr std::uint32_t kTextMode2 = 0x1D4;  // one more
inline constexpr std::uint32_t kPointSize = 0x1E0;  // i16, -1 = from the style
}  // namespace widget

namespace outline {
inline constexpr std::uint32_t kBrush = 0x08;  // ptr
inline constexpr std::uint32_t kWidth = 0x10;  // float
inline constexpr std::uint32_t kMiter = 0x14;  // float
}  // namespace outline

namespace inventory {
inline constexpr std::uint32_t kMap = 0x10;     // ptr to the container map
inline constexpr std::uint32_t kRoots = 0x70;   // 13 item ptrs
inline constexpr std::uint32_t kRootCount = 13;
inline constexpr std::uint32_t kMapRoot = 0x70;  // in the map: one more root item
}  // namespace inventory

// The container for the bags the player has on them, one slot to a bag. The game asks for it by
// this name at 0x03705790; it is empty when no bag is worn. The car's trunk is another one:
// FD5F2FCB, in slot A772847C.
namespace carried {
inline constexpr std::uint32_t kContainer = 0xADD53A2D;
}  // namespace carried

namespace item {
inline constexpr std::uint32_t kQuantity = 0x18;  // i64
inline constexpr std::uint32_t kId = 0x20;        // two u64
inline constexpr std::uint32_t kInfo = 0x38;      // ptr
inline constexpr std::uint32_t kSlot = 0x40;      // name hash
}  // namespace item

namespace item_info {
inline constexpr std::uint32_t kName = 0x08;      // name hash
inline constexpr std::uint32_t kCategory = 0x10;  // name hash
}  // namespace item_info

namespace loot_config {
inline constexpr std::uint32_t kRules = 0x120;      // ptr
inline constexpr std::uint32_t kRuleCount = 0x128;  // u16
}  // namespace loot_config

namespace prices {
inline constexpr std::uint32_t kItems = 0x60;      // ptr to entries sorted by item name
inline constexpr std::uint32_t kItemCount = 0x68;  // u16
inline constexpr std::uint32_t kEntrySize = 0x28;
inline constexpr std::uint32_t kList = 0x18;       // in an entry: ptr
inline constexpr std::uint32_t kListCount = 0x20;  // u16
}  // namespace prices
