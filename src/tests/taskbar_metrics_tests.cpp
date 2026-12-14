#include <gtest/gtest.h>

#include "TaskbarMetrics.h"
#include "TaskbarModule.h"

namespace copysab {

TEST(TaskbarMetrics, NormalButtonsAt96Dpi) {
    TaskbarSettings settings;
    settings.smallButtons = false;
    settings.showLabels = false;
    settings.taskbarPosition = 0;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 96);

    EXPECT_EQ(metrics.taskbarHeight, 48);
    EXPECT_EQ(metrics.buttonHeight, 40);
    EXPECT_EQ(metrics.buttonWidth, 46);
    EXPECT_EQ(metrics.iconSize, 24);
    EXPECT_EQ(metrics.horizontalPadding, 4);
    EXPECT_EQ(metrics.verticalPadding, 4);
    EXPECT_EQ(metrics.labelHeight, 0);
}

TEST(TaskbarMetrics, SmallButtonsAt96Dpi) {
    TaskbarSettings settings;
    settings.smallButtons = true;
    settings.showLabels = false;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 96);

    EXPECT_EQ(metrics.taskbarHeight, 30);
    EXPECT_EQ(metrics.buttonHeight, 24);
    EXPECT_EQ(metrics.buttonWidth, 46);
    EXPECT_EQ(metrics.iconSize, 16);
    EXPECT_EQ(metrics.horizontalPadding, 2);
    EXPECT_EQ(metrics.verticalPadding, 2);
    EXPECT_EQ(metrics.labelHeight, 0);
}

TEST(TaskbarMetrics, LabelsIncreaseButtonWidthAt96Dpi) {
    TaskbarSettings settings;
    settings.smallButtons = false;
    settings.showLabels = true;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 96);

    EXPECT_EQ(metrics.buttonWidth, 160);
    EXPECT_EQ(metrics.labelHeight, 16);
}

TEST(TaskbarMetrics, ScalesTo144Dpi) {
    TaskbarSettings settings;
    settings.smallButtons = false;
    settings.showLabels = false;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 144);

    EXPECT_EQ(metrics.taskbarHeight, 72);
    EXPECT_EQ(metrics.buttonHeight, 60);
    EXPECT_EQ(metrics.buttonWidth, 69);
    EXPECT_EQ(metrics.iconSize, 36);
    EXPECT_EQ(metrics.horizontalPadding, 6);
    EXPECT_EQ(metrics.verticalPadding, 6);
}

TEST(TaskbarMetrics, ScalesTo192Dpi) {
    TaskbarSettings settings;
    settings.smallButtons = true;
    settings.showLabels = true;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 192);

    EXPECT_EQ(metrics.taskbarHeight, 60);
    EXPECT_EQ(metrics.buttonHeight, 48);
    EXPECT_EQ(metrics.buttonWidth, 320);
    EXPECT_EQ(metrics.iconSize, 32);
    EXPECT_EQ(metrics.horizontalPadding, 4);
    EXPECT_EQ(metrics.verticalPadding, 4);
    EXPECT_EQ(metrics.labelHeight, 32);
}

TEST(TaskbarMetrics, DefaultsTo96DpiForInvalidDpi) {
    TaskbarSettings settings;

    const TaskbarMetrics metrics = ComputeMetrics(settings, 0);

    EXPECT_EQ(metrics.taskbarHeight, 48);
    EXPECT_EQ(metrics.iconSize, 24);
}

TEST(TaskbarMetrics, AllPositionsProduceValidMetrics) {
    for (int position = 0; position < 4; ++position) {
        TaskbarSettings settings;
        settings.taskbarPosition = position;

        const TaskbarMetrics metrics = ComputeMetrics(settings, 96);
        EXPECT_GE(metrics.taskbarHeight, 1);
    }
}

} // namespace copysab
