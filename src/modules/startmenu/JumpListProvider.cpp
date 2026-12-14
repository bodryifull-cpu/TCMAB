#include "JumpListProvider.h"

#include "Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace copysab {

namespace {

// RAII initializer for COM on the current thread.
// Handles the cases where COM is already initialized (S_FALSE or RPC_E_CHANGED_MODE)
// so we only uninitialize when we actually incremented the initialization count.
class ComInitialize {
public:
    ComInitialize() : m_initialized(false) {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (hr == S_OK) {
            m_initialized = true;
        }
    }

    ComInitialize(const ComInitialize&) = delete;
    ComInitialize& operator=(const ComInitialize&) = delete;

    ~ComInitialize() {
        if (m_initialized) {
            CoUninitialize();
        }
    }

private:
    bool m_initialized;
};

// Minimal COM smart pointer to avoid manual Release calls and leaks.
template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    explicit ComPtr(T* ptr) : m_ptr(ptr) {}

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    ComPtr(ComPtr&& other) noexcept : m_ptr(other.m_ptr) {
        other.m_ptr = nullptr;
    }

    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            Reset();
            m_ptr = other.m_ptr;
            other.m_ptr = nullptr;
        }
        return *this;
    }

    ~ComPtr() {
        Reset();
    }

    T* Get() const { return m_ptr; }
    T* operator->() const { return m_ptr; }
    T** AddressOf() { return &m_ptr; }

    void Reset() {
        if (m_ptr != nullptr) {
            m_ptr->Release();
            m_ptr = nullptr;
        }
    }

private:
    T* m_ptr = nullptr;
};

std::wstring GetShortcutName(const std::filesystem::path& shortcutPath) {
    return shortcutPath.stem().wstring();
}

std::vector<std::wstring> GetDefaultPinnedPaths() {
    std::vector<std::wstring> paths;

    wchar_t* appDataPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appDataPath))) {
        paths.emplace_back(std::filesystem::path(appDataPath) / L"Microsoft" / L"Windows" / L"Start Menu" / L"Programs");
        CoTaskMemFree(appDataPath);
    }

    wchar_t* programDataPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonStartMenu, 0, nullptr, &programDataPath))) {
        paths.emplace_back(std::filesystem::path(programDataPath) / L"Programs");
        CoTaskMemFree(programDataPath);
    }

    return paths;
}

std::wstring GetDefaultRecentPath() {
    wchar_t* recentPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Recent, 0, nullptr, &recentPath))) {
        std::wstring result(recentPath);
        CoTaskMemFree(recentPath);
        return result;
    }
    return {};
}

} // namespace

bool ResolveShortcut(const std::wstring& shortcutPath, StartMenuItem& item) {
    ComInitialize com;

    ComPtr<IShellLinkW> shellLink;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                  reinterpret_cast<void**>(shellLink.AddressOf()));
    if (FAILED(hr)) {
        Logger::Error(L"ResolveShortcut: CoCreateInstance failed for '{}'", shortcutPath);
        return false;
    }

    ComPtr<IPersistFile> persistFile;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(persistFile.AddressOf()));
    if (FAILED(hr)) {
        Logger::Error(L"ResolveShortcut: QueryInterface(IPersistFile) failed for '{}'", shortcutPath);
        return false;
    }

    hr = persistFile->Load(shortcutPath.c_str(), STGM_READ);
    if (FAILED(hr)) {
        Logger::Error(L"ResolveShortcut: IPersistFile::Load failed for '{}'", shortcutPath);
        return false;
    }

    constexpr int kMaxTargetPath = MAX_PATH;
    constexpr int kMaxArguments = 1024;
    constexpr int kMaxIconPath = MAX_PATH;

    wchar_t targetPath[kMaxTargetPath]{};
    hr = shellLink->GetPath(targetPath, kMaxTargetPath, nullptr, SLGP_RAWPATH);
    if (FAILED(hr)) {
        Logger::Warn(L"ResolveShortcut: GetPath failed for '{}'", shortcutPath);
    }

    wchar_t arguments[kMaxArguments]{};
    hr = shellLink->GetArguments(arguments, kMaxArguments);
    if (FAILED(hr)) {
        Logger::Warn(L"ResolveShortcut: GetArguments failed for '{}'", shortcutPath);
    }

    int iconIndex = 0;
    wchar_t iconPath[kMaxIconPath]{};
    hr = shellLink->GetIconLocation(iconPath, kMaxIconPath, &iconIndex);
    if (FAILED(hr)) {
        Logger::Warn(L"ResolveShortcut: GetIconLocation failed for '{}'", shortcutPath);
    }

    item.name = GetShortcutName(shortcutPath);
    item.path = targetPath;
    item.arguments = arguments;
    item.iconPath = iconPath;
    item.iconIndex = iconIndex;
    return true;
}

std::vector<StartMenuItem> GetPinnedApps() {
    return GetPinnedApps(GetDefaultPinnedPaths());
}

std::vector<StartMenuItem> GetPinnedApps(const std::vector<std::wstring>& paths) {
    std::vector<StartMenuItem> items;

    ComInitialize com;

    for (const std::wstring& basePath : paths) {
        if (basePath.empty()) {
            continue;
        }

        std::error_code ec;
        if (!std::filesystem::exists(basePath, ec)) {
            continue;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(basePath, ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }

            const std::filesystem::path& path = entry.path();
            if (path.extension() != L".lnk") {
                continue;
            }

            StartMenuItem item;
            if (ResolveShortcut(path.wstring(), item)) {
                items.push_back(std::move(item));
            }
        }
    }

    return items;
}

std::vector<StartMenuItem> GetRecentApps(size_t maxCount) {
    return GetRecentApps(GetDefaultRecentPath(), maxCount);
}

std::vector<StartMenuItem> GetRecentApps(const std::wstring& recentPath, size_t maxCount) {
    std::vector<StartMenuItem> items;

    if (recentPath.empty() || maxCount == 0) {
        return items;
    }

    ComInitialize com;

    std::error_code ec;
    if (!std::filesystem::exists(recentPath, ec)) {
        Logger::Warn(L"GetRecentApps: recent path does not exist: '{}'", recentPath);
        return items;
    }

    struct ScoredItem {
        StartMenuItem item;
        std::filesystem::file_time_type mtime;
    };
    std::vector<ScoredItem> scored;

    for (const auto& entry : std::filesystem::directory_iterator(recentPath, ec)) {
        if (!entry.is_regular_file(ec)) {
            continue;
        }

        const std::filesystem::path& path = entry.path();
        if (path.extension() != L".lnk") {
            continue;
        }

        StartMenuItem item;
        if (!ResolveShortcut(path.wstring(), item)) {
            continue;
        }

        const auto mtime = entry.last_write_time(ec);
        scored.push_back(ScoredItem{std::move(item), mtime});
    }

    std::sort(scored.begin(), scored.end(), [](const ScoredItem& a, const ScoredItem& b) {
        return a.mtime > b.mtime;
    });

    const size_t count = std::min(maxCount, scored.size());
    items.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        items.push_back(std::move(scored[i].item));
    }

    return items;
}

} // namespace copysab
