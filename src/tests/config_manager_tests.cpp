#include <gtest/gtest.h>

#include "ConfigManager.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace copysab {
namespace {

std::wstring MakeUniqueTempConfigPath() {
    static std::atomic<int> counter{0};
    std::filesystem::path dir =
        std::filesystem::temp_directory_path() /
        "copysab_config_tests" /
        std::to_string(counter.fetch_add(1));
    std::filesystem::create_directories(dir);
    return (dir / "config.json").wstring();
}

void WriteUtf8File(const std::wstring& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
}

class ConfigManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        path_ = MakeUniqueTempConfigPath();
    }

    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(std::filesystem::path(path_).parent_path(), ec);
    }

    std::wstring path_;
};

TEST_F(ConfigManagerTest, DefaultConfigIsReturnedAndPersisted) {
    ConfigManager manager(path_);
    const AppConfig config = manager.Load();

    EXPECT_FALSE(config.taskbar.enabled);
    EXPECT_FALSE(config.taskbarConfig.combineButtons);
    EXPECT_TRUE(config.taskbarConfig.showLabels);
    EXPECT_EQ(config.taskbarConfig.taskbarPosition, TaskbarPosition::Bottom);
    EXPECT_FALSE(config.taskbarConfig.smallButtons);
    EXPECT_FALSE(config.taskbarConfig.classicTray);
    EXPECT_FALSE(config.startMenu.enabled);
    EXPECT_TRUE(config.explorer.enabled);

    EXPECT_TRUE(std::filesystem::exists(path_));
}

TEST_F(ConfigManagerTest, RoundTripPreservesValues) {
    ConfigManager manager(path_);

    AppConfig original;
    original.taskbar.enabled = false;
    original.taskbarConfig.combineButtons = true;
    original.taskbarConfig.showLabels = false;
    original.taskbarConfig.taskbarPosition = TaskbarPosition::Top;
    original.taskbarConfig.smallButtons = true;
    original.taskbarConfig.classicTray = true;
    original.startMenu.enabled = false;
    original.explorer.enabled = false;

    manager.Save(original);
    const AppConfig loaded = manager.Load();

    EXPECT_EQ(loaded.taskbar.enabled, original.taskbar.enabled);
    EXPECT_EQ(loaded.taskbarConfig.combineButtons, original.taskbarConfig.combineButtons);
    EXPECT_EQ(loaded.taskbarConfig.showLabels, original.taskbarConfig.showLabels);
    EXPECT_EQ(loaded.taskbarConfig.taskbarPosition, original.taskbarConfig.taskbarPosition);
    EXPECT_EQ(loaded.taskbarConfig.smallButtons, original.taskbarConfig.smallButtons);
    EXPECT_EQ(loaded.taskbarConfig.classicTray, original.taskbarConfig.classicTray);
    EXPECT_EQ(loaded.startMenu.enabled, original.startMenu.enabled);
    EXPECT_EQ(loaded.explorer.enabled, original.explorer.enabled);
}

TEST_F(ConfigManagerTest, InvalidJsonFallsBackToDefaults) {
    WriteUtf8File(path_, "{ this is not valid json }");

    ConfigManager manager(path_);
    const AppConfig config = manager.Load();

    EXPECT_EQ(config.taskbarConfig.taskbarPosition, TaskbarPosition::Bottom);
    EXPECT_FALSE(config.startMenu.enabled);
}

TEST_F(ConfigManagerTest, InvalidTaskbarPositionFallsBackToDefault) {
    WriteUtf8File(path_, R"({"taskbar":{"enabled":true,"taskbar_position":7}})");

    ConfigManager manager(path_);
    const AppConfig config = manager.Load();

    EXPECT_EQ(config.taskbarConfig.taskbarPosition, TaskbarPosition::Bottom);
    EXPECT_TRUE(config.taskbar.enabled);
}

TEST_F(ConfigManagerTest, ThreadSafetySmoke) {
    ConfigManager manager(path_);
    manager.Load();

    std::atomic<bool> failed{false};
    std::vector<std::thread> threads;

    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&]() {
            for (int j = 0; j < 100; ++j) {
                const AppConfig config = manager.Load();
                const int position = static_cast<int>(config.taskbarConfig.taskbarPosition);
                if (position < 0 || position > 3) {
                    failed = true;
                }
            }
        });
    }

    threads.emplace_back([&]() {
        for (int j = 0; j < 100; ++j) {
            AppConfig config = manager.Load();
            config.taskbarConfig.showLabels = !config.taskbarConfig.showLabels;
            config.taskbarConfig.smallButtons = !config.taskbarConfig.smallButtons;
            manager.Save(config);
        }
    });

    for (auto& t : threads) {
        t.join();
    }

    EXPECT_FALSE(failed);
}

} // namespace
} // namespace copysab
