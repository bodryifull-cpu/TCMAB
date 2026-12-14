#include "StartMenuWindowLayout.h"

#include <algorithm>
#include <utility>

namespace copysab {

ThemeColors GetThemeColors(bool dark) {
    if (dark) {
        return ThemeColors{
            RGB(31, 31, 31),    // menuBackground
            RGB(76, 76, 76),    // menuBorder
            RGB(255, 255, 255), // itemText
            RGB(66, 66, 66),    // itemHighlight
            RGB(255, 255, 255), // itemHighlightText
            RGB(76, 76, 76),    // separator
            RGB(41, 41, 41),    // searchBackground
            RGB(255, 255, 255), // searchText
            RGB(76, 76, 76),    // searchBorder
            RGB(160, 160, 160), // searchPrompt
            RGB(41, 41, 41),    // rightColumnBackground
            RGB(66, 66, 66),    // powerButtonBackground
            RGB(255, 255, 255)  // powerButtonText
        };
    }
    return ThemeColors{
        RGB(240, 240, 240), // menuBackground
        RGB(200, 200, 200), // menuBorder
        RGB(0, 0, 0),       // itemText
        RGB(210, 210, 210), // itemHighlight
        RGB(0, 0, 0),       // itemHighlightText
        RGB(200, 200, 200), // separator
        RGB(255, 255, 255), // searchBackground
        RGB(0, 0, 0),       // searchText
        RGB(200, 200, 200), // searchBorder
        RGB(128, 128, 128), // searchPrompt
        RGB(235, 235, 235), // rightColumnBackground
        RGB(220, 220, 220), // powerButtonBackground
        RGB(0, 0, 0)        // powerButtonText
    };
}

namespace {

constexpr int kBaseDpi = 96;

constexpr int kBasePadding = 8;
constexpr int kBaseItemHeight = 32;
constexpr int kBaseIconSize = 24;
constexpr int kBaseSeparatorHeight = 1;
constexpr int kBaseSearchHeight = 32;
constexpr int kBaseLeftColumnWidth = 256;
constexpr int kBaseRightColumnWidth = 160;
constexpr int kBasePowerButtonHeight = 32;
constexpr int kBaseMinMenuWidth = 320;
constexpr int kBaseMinMenuHeight = 320;

int ScaleValue(int value, int dpi) {
    return MulDiv(value, dpi, kBaseDpi);
}

} // namespace

LayoutMetrics ComputeLayoutMetrics(int dpi, int pinnedCount, int recentCount) {
    if (dpi <= 0) {
        dpi = kBaseDpi;
    }

    LayoutMetrics metrics;
    metrics.dpi = dpi;
    metrics.padding = ScaleValue(kBasePadding, dpi);
    metrics.itemHeight = ScaleValue(kBaseItemHeight, dpi);
    metrics.iconSize = ScaleValue(kBaseIconSize, dpi);
    metrics.separatorHeight = ScaleValue(kBaseSeparatorHeight, dpi);
    metrics.searchHeight = ScaleValue(kBaseSearchHeight, dpi);
    metrics.leftColumnWidth = ScaleValue(kBaseLeftColumnWidth, dpi);
    metrics.rightColumnWidth = ScaleValue(kBaseRightColumnWidth, dpi);
    metrics.powerButtonHeight = ScaleValue(kBasePowerButtonHeight, dpi);
    metrics.minMenuWidth = ScaleValue(kBaseMinMenuWidth, dpi);
    metrics.minMenuHeight = ScaleValue(kBaseMinMenuHeight, dpi);

    const int footerHeight = metrics.padding + metrics.searchHeight + metrics.padding;

    const int pinnedHeight = pinnedCount * metrics.itemHeight;
    const int recentHeight = recentCount * metrics.itemHeight;
    const int separatorGap = (pinnedCount > 0 && recentCount > 0)
                                 ? (metrics.padding + metrics.separatorHeight + metrics.padding)
                                 : 0;
    const int leftContentHeight = pinnedHeight + separatorGap + recentHeight;

    const int rightContentHeight = static_cast<int>(4 * metrics.itemHeight);

    const int contentHeight = (std::max)(leftContentHeight, rightContentHeight) + footerHeight;

    metrics.menuWidth = metrics.leftColumnWidth + metrics.rightColumnWidth;
    metrics.menuHeight = (std::max)(contentHeight + 2 * metrics.padding, metrics.minMenuHeight);

    return metrics;
}

LayoutRects ComputeLayout(const RECT& workArea, int dpi, int pinnedCount, int recentCount) {
    const LayoutMetrics metrics = ComputeLayoutMetrics(dpi, pinnedCount, recentCount);
    const int footerHeight = metrics.padding + metrics.searchHeight + metrics.padding;

    LayoutRects layout;
    layout.metrics = metrics;

    // Anchor to the bottom-left of the work area.
    layout.menu.left = workArea.left;
    layout.menu.right = workArea.left + metrics.menuWidth;
    layout.menu.bottom = workArea.bottom;
    layout.menu.top = workArea.bottom - metrics.menuHeight;

    // Clamp horizontally.
    if (layout.menu.right > workArea.right) {
        const int overflow = layout.menu.right - workArea.right;
        layout.menu.left -= overflow;
        layout.menu.right -= overflow;
    }

    // Clamp vertically.
    if (layout.menu.top < workArea.top) {
        layout.menu.top = workArea.top;
        layout.menu.bottom = workArea.top + metrics.menuHeight;
    }

    // Left program column occupies most of the width.
    layout.leftColumn.left = layout.menu.left;
    layout.leftColumn.right = layout.menu.left + metrics.leftColumnWidth;
    layout.leftColumn.top = layout.menu.top + metrics.padding;
    layout.leftColumn.bottom = layout.menu.bottom - footerHeight;

    // Right system-links column fills the remainder.
    layout.rightColumn.left = layout.leftColumn.right;
    layout.rightColumn.right = layout.menu.right;
    layout.rightColumn.top = layout.menu.top;
    layout.rightColumn.bottom = layout.menu.bottom - footerHeight;

    // Program items in the left column.
    int y = layout.leftColumn.top;
    for (int i = 0; i < pinnedCount; ++i) {
        RECT item{};
        item.left = layout.leftColumn.left;
        item.right = layout.leftColumn.right;
        item.top = y;
        item.bottom = y + metrics.itemHeight;
        layout.leftItems.push_back(item);
        y += metrics.itemHeight;
    }

    if (pinnedCount > 0 && recentCount > 0) {
        layout.separator.left = layout.leftColumn.left + metrics.padding;
        layout.separator.right = layout.leftColumn.right - metrics.padding;
        layout.separator.top = y + metrics.padding;
        layout.separator.bottom = layout.separator.top + metrics.separatorHeight;
        y = layout.separator.bottom + metrics.padding;
    }

    for (int i = 0; i < recentCount; ++i) {
        RECT item{};
        item.left = layout.leftColumn.left;
        item.right = layout.leftColumn.right;
        item.top = y;
        item.bottom = y + metrics.itemHeight;
        layout.leftItems.push_back(item);
        y += metrics.itemHeight;
    }

    // System links in the right column.
    y = layout.rightColumn.top + metrics.padding;
    for (int i = 0; i < 4; ++i) {
        RECT item{};
        item.left = layout.rightColumn.left + metrics.padding;
        item.right = layout.rightColumn.right - metrics.padding;
        item.top = y;
        item.bottom = y + metrics.itemHeight;
        layout.rightItems.push_back(item);
        y += metrics.itemHeight;
    }

    // Search box spans the left column in the footer.
    const int footerTop = layout.menu.bottom - footerHeight;
    layout.searchBox.left = layout.menu.left + metrics.padding;
    layout.searchBox.right = layout.menu.left + metrics.leftColumnWidth - metrics.padding;
    layout.searchBox.top = footerTop + metrics.padding;
    layout.searchBox.bottom = layout.searchBox.top + metrics.searchHeight;

    // Power button sits in the right column of the footer.
    layout.powerButton.left = layout.rightColumn.left + metrics.padding;
    layout.powerButton.right = layout.rightColumn.right - metrics.padding;
    layout.powerButton.top = footerTop + metrics.padding;
    layout.powerButton.bottom = layout.powerButton.top + metrics.powerButtonHeight;

    return layout;
}

} // namespace copysab
