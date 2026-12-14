#include <gtest/gtest.h>

#include "HookEngine.h"
#include "StartMenuModule.h"
#include "SymbolResolver.h"

namespace copysab {

namespace {

class StartMenuModuleTest : public ::testing::Test {
protected:
    void SetUp() override {
        SetStartMenuModuleHeadlessForTests(true);
    }

    void TearDown() override {
        ShutdownStartMenuModule(engine_);
        SetStartMenuModuleHeadlessForTests(false);
    }

    HookEngine engine_;
    SymbolResolver symbols_;
};

StartMenuSettings DefaultSettings() {
    StartMenuSettings settings;
    settings.enabled = true;
    settings.maxRecentItems = 10;
    settings.interceptWinKey = true;
    return settings;
}

TEST_F(StartMenuModuleTest, InitializeShutdownAreIdempotent) {
    const StartMenuSettings settings = DefaultSettings();

    EXPECT_TRUE(InitializeStartMenuModule(engine_, symbols_, settings));
    EXPECT_TRUE(IsStartMenuModuleActive());

    EXPECT_TRUE(InitializeStartMenuModule(engine_, symbols_, settings));
    EXPECT_TRUE(IsStartMenuModuleActive());

    ShutdownStartMenuModule(engine_);
    EXPECT_FALSE(IsStartMenuModuleActive());

    ShutdownStartMenuModule(engine_);
    EXPECT_FALSE(IsStartMenuModuleActive());
}

TEST_F(StartMenuModuleTest, ApplyDisabledShutsDownModule) {
    ASSERT_TRUE(InitializeStartMenuModule(engine_, symbols_, DefaultSettings()));
    ASSERT_TRUE(IsStartMenuModuleActive());

    StartMenuSettings disabled = DefaultSettings();
    disabled.enabled = false;
    EXPECT_TRUE(ApplyStartMenuSettings(disabled));
    EXPECT_FALSE(IsStartMenuModuleActive());
}

TEST_F(StartMenuModuleTest, ReinitializeAfterShutdownWorks) {
    const StartMenuSettings settings = DefaultSettings();

    ASSERT_TRUE(InitializeStartMenuModule(engine_, symbols_, settings));
    ASSERT_TRUE(IsStartMenuModuleActive());

    ShutdownStartMenuModule(engine_);
    ASSERT_FALSE(IsStartMenuModuleActive());

    EXPECT_TRUE(InitializeStartMenuModule(engine_, symbols_, settings));
    EXPECT_TRUE(IsStartMenuModuleActive());
}

TEST_F(StartMenuModuleTest, ApplyTogglesInterceptionWithoutCrashing) {
    ASSERT_TRUE(InitializeStartMenuModule(engine_, symbols_, DefaultSettings()));
    ASSERT_TRUE(IsStartMenuModuleActive());

    StartMenuSettings noIntercept = DefaultSettings();
    noIntercept.interceptWinKey = false;
    EXPECT_TRUE(ApplyStartMenuSettings(noIntercept));
    EXPECT_TRUE(IsStartMenuModuleActive());

    StartMenuSettings withIntercept = DefaultSettings();
    withIntercept.interceptWinKey = true;
    EXPECT_TRUE(ApplyStartMenuSettings(withIntercept));
    EXPECT_TRUE(IsStartMenuModuleActive());
}

TEST_F(StartMenuModuleTest, ApplyReinitializesAfterDisabled) {
    const StartMenuSettings settings = DefaultSettings();

    ASSERT_TRUE(ApplyStartMenuSettings(engine_, settings));
    ASSERT_TRUE(IsStartMenuModuleActive());

    StartMenuSettings disabled = settings;
    disabled.enabled = false;
    EXPECT_TRUE(ApplyStartMenuSettings(engine_, disabled));
    EXPECT_FALSE(IsStartMenuModuleActive());

    EXPECT_TRUE(ApplyStartMenuSettings(engine_, settings));
    EXPECT_TRUE(IsStartMenuModuleActive());
}

} // namespace

} // namespace copysab
