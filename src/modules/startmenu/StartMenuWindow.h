#pragma once

#include "IconCache.h"
#include "JumpListProvider.h"
#include "SearchProvider.h"
#include "StartMenuWindowLayout.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace copysab {

// Classic Windows 7-style Start Menu window.
// The window runs on its own thread with a message loop. The public methods
// (Start, Stop, Toggle, IsVisible) are thread-safe and may be called from any
// thread, including the StartMenuInterception hook callback.
class StartMenuWindow {
public:
    StartMenuWindow();
    virtual ~StartMenuWindow();

    StartMenuWindow(const StartMenuWindow&) = delete;
    StartMenuWindow& operator=(const StartMenuWindow&) = delete;

    // Creates the worker thread, window, search index, and loads pinned/recent items.
    virtual bool Start();

    // Destroys the window and stops the worker thread.
    virtual void Stop();

    // Shows the window if hidden, hides it if visible. Positions the window
    // above the taskbar Start button when possible.
    virtual void Toggle();

    // Returns whether the window is currently visible.
    virtual bool IsVisible() const;

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void RunWindowThread();
    void ShowMenu();
    void HideMenu();
    void UpdatePosition();
    void LoadItems();
    void BuildSearchIndex();
    void LaunchItem(const StartMenuItem& item);
    void LaunchPath(const std::wstring& path, const std::wstring& arguments);
    void ShowPowerMenu();
    void UpdateSearchResults();

    void OnPaint(HWND hwnd);
    void OnMouseMove(HWND hwnd, int x, int y);
    void OnLButtonUp(HWND hwnd, int x, int y);
    void OnKeyDown(HWND hwnd, WPARAM vk);
    void OnChar(HWND hwnd, WPARAM ch);

    bool IsDarkMode() const;
    void GetLeftItemCounts(int& pinnedCount, int& recentCount);

    std::atomic<bool> m_started{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_visible{false};
    std::thread m_windowThread;
    DWORD m_windowThreadId = 0;
    HWND m_hwnd = nullptr;
    HANDLE m_readyEvent = nullptr;

    std::mutex m_itemsMutex;
    std::vector<StartMenuItem> m_pinnedItems;
    std::vector<StartMenuItem> m_recentItems;
    std::vector<StartMenuItem> m_rightColumnItems;
    std::vector<SearchResult> m_searchResults;

    std::wstring m_searchText;
    int m_hotItem = -1;
    int m_hotSide = -1;
    int m_dpi = USER_DEFAULT_SCREEN_DPI;

    IconCache m_iconCache;

    std::unique_ptr<SearchProvider> m_searchProvider;
};

} // namespace copysab
