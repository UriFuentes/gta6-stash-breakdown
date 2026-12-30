#include <gtest/gtest.h>

#include "core/money.h"

TEST(Money, ReadsWhatTheHudWrites) {
  EXPECT_EQ(parseMoney("$4,740"), 4740);
  EXPECT_EQ(parseMoney("$0"), 0);
  EXPECT_EQ(parseMoney("$1,234,567"), 1234567);
}

TEST(Money, RejectsEverythingElse) {
  for (const char* t : {"", "$", "4,740", "$4,740 / $5,000", "Sold for $40", "-$40x", "$abc",
                        "$99999999999999999999999999"})
    EXPECT_FALSE(parseMoney(t)) << t;
}

TEST(Money, SeesThroughMarkupAndCents) {
  for (const char* t : {"$4,740", " $4,740\n", "<C>$4,740</C>", "~g~$4,740~s~", "$4,740.00",
                        "~fo|$font7~$4,740~fo~", "$\xC2\xA0" "4,740"})
    EXPECT_EQ(parseUiMoney(t), 4740) << t;
  for (const char* t : {"~$4,740", "<C$4,740", "$4,740 x2", "4,740", ".00", ""})
    EXPECT_FALSE(parseUiMoney(t)) << t;
}

TEST(Money, FormatsAndReadsBack) {
  EXPECT_EQ(formatMoney(4740), "$4,740");
  EXPECT_EQ(formatMoney(0), "$0");
  for (std::int64_t v : {1ll, 999ll, 1000ll, 100000ll, 1000001ll, 987654321ll})
    EXPECT_EQ(parseMoney(formatMoney(v)), v);
}

TEST(Money, LongerIsWider) {
  EXPECT_GT(moneyWidth("$1,000"), moneyWidth("$100"));
  EXPECT_GT(moneyWidth("$100"), 0);
}
