#include <ContextMenuHooks.h>

#include <gtest/gtest.h>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {
namespace {

class ExplorerRegistryTest : public ::testing::Test {
protected:
    void SetUp() override {
        originallyEnabled_ = IsClassicContextMenuEnabled();
    }

    void TearDown() override {
        bool restartRequired = false;
        if (originallyEnabled_) {
            EnableClassicContextMenuViaRegistry(&restartRequired);
        } else {
            DisableClassicContextMenuViaRegistry(&restartRequired);
        }
        (void)restartRequired;
    }

    bool originallyEnabled_ = false;
};

TEST_F(ExplorerRegistryTest, EnableCreatesKeyAndReportsEnabled) {
    bool restartRequired = false;
    ASSERT_TRUE(EnableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_TRUE(restartRequired);
    EXPECT_TRUE(IsClassicContextMenuEnabled());
}

TEST_F(ExplorerRegistryTest, EnableIsIdempotent) {
    bool restartRequired = false;
    ASSERT_TRUE(EnableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_TRUE(IsClassicContextMenuEnabled());

    restartRequired = false;
    ASSERT_TRUE(EnableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_TRUE(IsClassicContextMenuEnabled());
}

TEST_F(ExplorerRegistryTest, DisableRemovesKeyAndReportsDisabled) {
    bool restartRequired = false;
    ASSERT_TRUE(EnableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_TRUE(IsClassicContextMenuEnabled());

    restartRequired = false;
    ASSERT_TRUE(DisableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_TRUE(restartRequired);
    EXPECT_FALSE(IsClassicContextMenuEnabled());
}

TEST_F(ExplorerRegistryTest, DisableIsIdempotent) {
    bool restartRequired = false;
    ASSERT_TRUE(DisableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_FALSE(IsClassicContextMenuEnabled());

    restartRequired = false;
    ASSERT_TRUE(DisableClassicContextMenuViaRegistry(&restartRequired));
    EXPECT_FALSE(IsClassicContextMenuEnabled());
}

TEST_F(ExplorerRegistryTest, RestoreOriginalState) {
    bool restartRequired = false;
    if (originallyEnabled_) {
        ASSERT_TRUE(EnableClassicContextMenuViaRegistry(&restartRequired));
    } else {
        ASSERT_TRUE(DisableClassicContextMenuViaRegistry(&restartRequired));
    }
    EXPECT_EQ(IsClassicContextMenuEnabled(), originallyEnabled_);
}

} // namespace
} // namespace copysab
