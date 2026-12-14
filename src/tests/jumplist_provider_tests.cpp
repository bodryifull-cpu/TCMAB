#include <gtest/gtest.h>

#include "JumpListProvider.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shobjidl.h>

#include <filesystem>
#include <string>

namespace copysab {

namespace {

// RAII guard that removes a temporary directory on destruction.
class TempDirectory {
public:
    TempDirectory() = default;

    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    ~TempDirectory() {
        std::error_code ec;
        std::filesystem::remove_all(m_path, ec);
    }

    // Creates a unique temp directory. Returns true on success.
    bool Initialize() {
        wchar_t tempPath[MAX_PATH]{};
        const DWORD len = GetTempPathW(static_cast<DWORD>(std::size(tempPath)), tempPath);
        if (len == 0) {
            return false;
        }

        wchar_t subdir[MAX_PATH]{};
        const UINT ret = GetTempFileNameW(tempPath, L"cst", 0, subdir);
        if (ret == 0) {
            return false;
        }

        // GetTempFileNameW creates a file; delete it and create a directory with the same name.
        DeleteFileW(subdir);
        std::filesystem::create_directories(subdir);
        m_path = subdir;
        return true;
    }

    const std::wstring& Path() const { return m_path; }

private:
    std::wstring m_path;
};

// Minimal COM scope initializer that does not uninitialize a pre-existing apartment.
class ComScope {
public:
    ComScope() : m_needsUninit(false) {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (hr == S_OK) {
            m_needsUninit = true;
        }
    }

    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

    ~ComScope() {
        if (m_needsUninit) {
            CoUninitialize();
        }
    }

private:
    bool m_needsUninit;
};

// Creates a .lnk shortcut pointing at the supplied target and metadata.
bool CreateTestShortcut(const std::wstring& shortcutPath,
                        const std::wstring& targetPath,
                        const std::wstring& arguments,
                        const std::wstring& iconPath,
                        int iconIndex) {
    IShellLinkW* shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                  reinterpret_cast<void**>(&shellLink));
    if (FAILED(hr)) {
        return false;
    }

    shellLink->SetPath(targetPath.c_str());
    shellLink->SetArguments(arguments.c_str());
    shellLink->SetIconLocation(iconPath.c_str(), iconIndex);

    IPersistFile* persistFile = nullptr;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persistFile));
    shellLink->Release();
    if (FAILED(hr)) {
        return false;
    }

    hr = persistFile->Save(shortcutPath.c_str(), TRUE);
    persistFile->Release();
    return SUCCEEDED(hr);
}

} // namespace

TEST(JumpListProvider, ResolveShortcutResolvesTargetAndArgumentsAndIcon) {
    ComScope com;
    TempDirectory tempDir;
    ASSERT_TRUE(tempDir.Initialize());

    const std::wstring targetPath = L"C:\\Windows\\System32\\notepad.exe";
    const std::wstring arguments = L"test.txt";
    const std::wstring iconPath = L"C:\\Windows\\System32\\shell32.dll";
    constexpr int iconIndex = 5;
    const std::wstring shortcutPath = std::filesystem::path(tempDir.Path()) / L"test.lnk";

    ASSERT_TRUE(CreateTestShortcut(shortcutPath, targetPath, arguments, iconPath, iconIndex));

    StartMenuItem item;
    ASSERT_TRUE(ResolveShortcut(shortcutPath, item));

    EXPECT_EQ(item.name, L"test");
    EXPECT_EQ(item.path, targetPath);
    EXPECT_EQ(item.arguments, arguments);
    EXPECT_EQ(item.iconPath, iconPath);
    EXPECT_EQ(item.iconIndex, iconIndex);
}

TEST(JumpListProvider, GetPinnedAppsReturnsItemsFromProvidedPaths) {
    ComScope com;
    TempDirectory tempDir;
    ASSERT_TRUE(tempDir.Initialize());

    const std::wstring shortcutPath = std::filesystem::path(tempDir.Path()) / L"pinned.lnk";
    ASSERT_TRUE(CreateTestShortcut(shortcutPath, L"C:\\Windows\\explorer.exe", L"", L"", 0));

    const std::vector<StartMenuItem> items = GetPinnedApps({tempDir.Path()});
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].name, L"pinned");
    EXPECT_EQ(items[0].path, L"C:\\Windows\\explorer.exe");
}

TEST(JumpListProvider, GetRecentAppsReturnsItemsSortedByModificationTime) {
    ComScope com;
    TempDirectory tempDir;
    ASSERT_TRUE(tempDir.Initialize());

    const std::wstring olderPath = std::filesystem::path(tempDir.Path()) / L"older.lnk";
    const std::wstring newerPath = std::filesystem::path(tempDir.Path()) / L"newer.lnk";

    ASSERT_TRUE(CreateTestShortcut(olderPath, L"C:\\Windows\\notepad.exe", L"", L"", 0));
    Sleep(50);
    ASSERT_TRUE(CreateTestShortcut(newerPath, L"C:\\Windows\\calc.exe", L"", L"", 0));

    const std::vector<StartMenuItem> items = GetRecentApps(tempDir.Path(), 10);
    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(items[0].name, L"newer");
    EXPECT_EQ(items[1].name, L"older");
}

} // namespace copysab
