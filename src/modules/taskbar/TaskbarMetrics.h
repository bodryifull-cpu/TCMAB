#pragma once

namespace copysab {

struct TaskbarSettings;

struct TaskbarMetrics {
    int taskbarHeight = 0;
    int buttonHeight = 0;
    int buttonWidth = 0;
    int iconSize = 0;
    int horizontalPadding = 0;
    int verticalPadding = 0;
    int labelHeight = 0;
};

TaskbarMetrics ComputeMetrics(const TaskbarSettings& settings, int dpi);

} // namespace copysab
