#include <gtest/gtest.h>

#include "StartMenuWindowLayout.h"

namespace copysab {

TEST(StartMenuLayout, ScalesTo96Dpi) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 5, 5);

    EXPECT_EQ(layout.metrics.dpi, 96);
    EXPECT_EQ(layout.metrics.padding, 8);
    EXPECT_EQ(layout.metrics.itemHeight, 32);
    EXPECT_EQ(layout.metrics.iconSize, 24);
    EXPECT_GT(layout.menu.right - layout.menu.left, 0);
    EXPECT_GT(layout.menu.bottom - layout.menu.top, 0);
}

TEST(StartMenuLayout, ScalesTo144Dpi) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 144, 5, 5);

    EXPECT_EQ(layout.metrics.dpi, 144);
    EXPECT_EQ(layout.metrics.padding, 12);
    EXPECT_EQ(layout.metrics.itemHeight, 48);
    EXPECT_EQ(layout.metrics.iconSize, 36);
}

TEST(StartMenuLayout, ScalesTo192Dpi) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 192, 5, 5);

    EXPECT_EQ(layout.metrics.dpi, 192);
    EXPECT_EQ(layout.metrics.padding, 16);
    EXPECT_EQ(layout.metrics.itemHeight, 64);
    EXPECT_EQ(layout.metrics.iconSize, 48);
}

TEST(StartMenuLayout, EnforcesMinimumSize) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 0, 0);

    const int width = layout.menu.right - layout.menu.left;
    const int height = layout.menu.bottom - layout.menu.top;
    EXPECT_GE(width, layout.metrics.minMenuWidth);
    EXPECT_GE(height, layout.metrics.minMenuHeight);
}

TEST(StartMenuLayout, PlacesSeparatorBetweenPinnedAndRecent) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 3, 3);

    ASSERT_EQ(layout.leftItems.size(), 6u);
    const int separatorY = layout.separator.top;
    const int lastPinnedBottom = layout.leftItems[2].bottom;
    const int firstRecentTop = layout.leftItems[3].top;
    EXPECT_GT(separatorY, lastPinnedBottom);
    EXPECT_LT(separatorY, firstRecentTop);
}

TEST(StartMenuLayout, OmitsSeparatorWhenOnlyPinnedOrOnlyRecent) {
    const RECT workArea{0, 0, 1920, 1080};

    const auto pinnedOnly = ComputeLayout(workArea, 96, 3, 0);
    EXPECT_EQ(pinnedOnly.separator.top, pinnedOnly.separator.bottom);

    const auto recentOnly = ComputeLayout(workArea, 96, 0, 3);
    EXPECT_EQ(recentOnly.separator.top, recentOnly.separator.bottom);
}

TEST(StartMenuLayout, LeftColumnWidthMatchesMetrics) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 2, 2);

    const int leftWidth = layout.leftColumn.right - layout.leftColumn.left;
    EXPECT_EQ(leftWidth, layout.metrics.leftColumnWidth);
}

TEST(StartMenuLayout, RightColumnContainsSystemLinks) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 2, 2);

    EXPECT_EQ(layout.rightItems.size(), 4u);
}

TEST(StartMenuLayout, SearchBoxAndPowerButtonAreInFooter) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 96, 2, 2);

    EXPECT_GE(layout.searchBox.top, layout.leftColumn.bottom);
    EXPECT_GE(layout.powerButton.top, layout.rightColumn.bottom);
}

TEST(StartMenuLayout, DarkThemeDiffersFromLight) {
    const auto dark = GetThemeColors(true);
    const auto light = GetThemeColors(false);

    EXPECT_NE(dark.menuBackground, light.menuBackground);
    EXPECT_NE(dark.itemText, light.itemText);
    EXPECT_NE(dark.searchBackground, light.searchBackground);
}

TEST(StartMenuLayout, InvalidDpiFallsBackTo96) {
    const RECT workArea{0, 0, 1920, 1080};
    const auto layout = ComputeLayout(workArea, 0, 2, 2);

    EXPECT_EQ(layout.metrics.dpi, 96);
}

} // namespace copysab
