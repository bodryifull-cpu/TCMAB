#pragma once

#include <windows.h>

#include <vector>

namespace copysab {

// Color palette used to render the classic start menu.
struct ThemeColors {
    COLORREF menuBackground;
    COLORREF menuBorder;
    COLORREF itemText;
    COLORREF itemHighlight;
    COLORREF itemHighlightText;
    COLORREF separator;
    COLORREF searchBackground;
    COLORREF searchText;
    COLORREF searchBorder;
    COLORREF searchPrompt;
    COLORREF rightColumnBackground;
    COLORREF powerButtonBackground;
    COLORREF powerButtonText;
};

// Returns the color palette for the requested theme.
ThemeColors GetThemeColors(bool dark);

// DPI-aware metrics derived from the base 96-DPI design.
struct LayoutMetrics {
    int dpi = 96;
    int padding = 8;
    int itemHeight = 32;
    int iconSize = 24;
    int separatorHeight = 1;
    int searchHeight = 32;
    int leftColumnWidth = 256;
    int rightColumnWidth = 160;
    int powerButtonHeight = 32;
    int menuWidth = 416;
    int menuHeight = 480;
    int minMenuWidth = 320;
    int minMenuHeight = 320;
};

// Computes metrics for the given DPI and item counts.
LayoutMetrics ComputeLayoutMetrics(int dpi, int pinnedCount, int recentCount);

// Absolute rectangles used to render the menu inside a client area.
struct LayoutRects {
    LayoutMetrics metrics;
    RECT menu{};
    RECT leftColumn{};
    RECT rightColumn{};
    RECT separator{};
    RECT searchBox{};
    RECT powerButton{};
    std::vector<RECT> leftItems;
    std::vector<RECT> rightItems;
};

// Computes all render rectangles for the menu positioned inside |workArea|.
// The menu is anchored to the bottom-left of the work area and clamped to fit.
LayoutRects ComputeLayout(const RECT& workArea, int dpi, int pinnedCount, int recentCount);

} // namespace copysab
