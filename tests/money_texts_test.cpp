#include <gtest/gtest.h>

#include "game/money_texts.h"

TEST(MoneyTexts, RemembersAmountsLatestFirst) {
  MoneyTexts t;
  t.note(1, "$10");
  t.note(2, "$20");
  t.note(3, "hello");
  ASSERT_EQ(t.all().size(), 2u);
  EXPECT_EQ(t.all()[0].widget, 2u);
  const auto before = t.find(1)->changes;
  t.note(1, "$10");  // the same again is no change
  EXPECT_EQ(t.find(1)->changes, before);
  t.note(1, "$11");
  EXPECT_EQ(t.all()[0].widget, 1u);
  EXPECT_EQ(t.find(1)->amount, 11);
}

TEST(MoneyTexts, OtherTextTakesItOff) {
  MoneyTexts t;
  t.note(1, "$10");
  t.note(1, "EMPTY");
  EXPECT_FALSE(t.find(1));
  t.note(1, "$10");
  t.forget(1);
  EXPECT_FALSE(t.find(1));
  EXPECT_FALSE(t.find(0));
}

TEST(MoneyTexts, FullTableDropsTheOldest) {
  MoneyTexts t;
  for (std::uintptr_t w = 1; w <= 257; ++w) t.note(w, "$5");
  EXPECT_FALSE(t.find(1));
  EXPECT_TRUE(t.find(2));
  EXPECT_TRUE(t.find(257));
}
