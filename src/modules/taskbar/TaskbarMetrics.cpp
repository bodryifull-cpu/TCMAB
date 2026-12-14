#include "TaskbarMetrics.h"

#include "TaskbarModule.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

namespace {

constexpr int kBaseDpi = 96;

int ScaleForDpi(int value, int dpi) {
    if (dpi <= 0) {
        dpi = kBaseDpi;
    }
    return MulDiv(value, dpi, kBaseDpi);
}

} // namespace

TaskbarMetrics ComputeMetrics(const TaskbarSettings& settings, int dpi) {
    const int baseHeight = settings.smallButtons ? 30 : 48;
    const int baseButtonHeight = settings.smallButtons ? 24 : 40;
    const int baseButtonWidth = settings.showLabels ? 160 : 46;
    const int baseIconSize = settings.smallButtons ? 16 : 24;
    const int baseHorizontalPadding = settings.smallButtons ? 2 : 4;
    const int baseVerticalPadding = settings.smallButtons ? 2 : 4;
    const int baseLabelHeight = settings.showLabels ? 16 : 0;

    TaskbarMetrics metrics;
    metrics.taskbarHeight = ScaleForDpi(baseHeight, dpi);
    metrics.buttonHeight = ScaleForDpi(baseButtonHeight, dpi);
    metrics.buttonWidth = ScaleForDpi(baseButtonWidth, dpi);
    metrics.iconSize = ScaleForDpi(baseIconSize, dpi);
    metrics.horizontalPadding = ScaleForDpi(baseHorizontalPadding, dpi);
    metrics.verticalPadding = ScaleForDpi(baseVerticalPadding, dpi);
    metrics.labelHeight = ScaleForDpi(baseLabelHeight, dpi);
    return metrics;
}

} // namespace copysab
