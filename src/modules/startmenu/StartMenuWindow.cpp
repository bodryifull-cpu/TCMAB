#include "StartMenuWindow.h"

#include "Logger.h"
#include "PowerActions.h"

#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace copysab {

namespace {

constexpr wchar_t kWindowClassName[] = L"CopySABStartMenuWindow";
constexpr UINT kMsgShow = WM_APP + 1;
constexpr UINT kMsgHide = WM_APP + 2;
constexpr int kMaxRecentCount = 10;
constexpr size_t kMaxSearchResults = 20;
constexpr size_t kSystemLinkCount = 4;

const std::pair<std::wstring, std::wstring> kSystemLinks[] = {
    {L"Documents", L"shell:DocumentsLibrary"},
    {L"Pictures", L"shell:PicturesLibrary"},
    {L"Control Panel", L"shell:ControlPanelFolder"},
    {L"Computer", L"shell:MyComputerFolder"},
};

static_assert(std::size(kSystemLinks) == kSystemLinkCount, "System link array mismatch");

int GetWindowDpi(HWND hwnd) {
    using GetDpiForWindow_t = UINT(WINAPI*)(HWND);
    static const auto func = []() -> GetDpiForWindow_t {
        const HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32 == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<GetDpiForWindow_t>(GetProcAddress(user32, "GetDpiForWindow"));
    }();
    if (func == nullptr || hwnd == nullptr) {
        return USER_DEFAULT_SCREEN_DPI;
    }
    const UINT dpi = func(hwnd);
    return dpi == 0 ? USER_DEFAULT_SCREEN_DPI : static_cast<int>(dpi);
}

bool QueryAppsUseDarkMode() {
    using ShouldAppsUseDarkMode_t = BOOL(WINAPI*)();
    static const auto func = []() -> ShouldAppsUseDarkMode_t {
        const HMODULE uxtheme = LoadLibraryW(L"uxtheme.dll");
        if (uxtheme == nullptr) {
            return nullptr;
        }
        // ShouldAppsUseDarkMode is exported by ordinal 132 on Windows 10/11.
        return reinterpret_cast<ShouldAppsUseDarkMode_t>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(132)));
    }();
    if (func == nullptr) {
        return false;
    }
    return func() != FALSE;
}

RECT GetTaskbarStartButtonRect() {
    RECT rect{};
    const HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (taskbar == nullptr) {
        return rect;
    }
    const HWND start = FindWindowExW(taskbar, nullptr, L"Start", nullptr);
    if (start != nullptr && GetWindowRect(start, &rect) != FALSE) {
        return rect;
    }
    if (GetWindowRect(taskbar, &rect) != FALSE) {
        return rect;
    }
    return rect;
}

RECT GetPrimaryMonitorWorkArea() {
    RECT rect{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rect, 0);
    return rect;
}

bool IsEmptyRect(const RECT& rect) {
    return rect.left == 0 && rect.top == 0 && rect.right == 0 && rect.bottom == 0;
}

int HitTestItem(const std::vector<RECT>& items, int x, int y) {
    for (size_t i = 0; i < items.size(); ++i) {
        const RECT& rc = items[i];
        if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace

StartMenuWindow::StartMenuWindow() = default;

StartMenuWindow::~StartMenuWindow() {
    Stop();
}

bool StartMenuWindow::Start() {
    if (m_started.exchange(true)) {
        Logger::Warn(L"StartMenuWindow::Start called while already started");
        return false;
    }

    m_searchProvider = std::make_unique<SearchProvider>();
    LoadItems();
    BuildSearchIndex();

    m_readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (m_readyEvent == nullptr) {
        Logger::Error(L"StartMenuWindow::Start: failed to create ready event: {}", GetLastError());
        m_started.store(false);
        return false;
    }

    m_stopRequested.store(false);
    m_windowThread = std::thread(&StartMenuWindow::RunWindowThread, this);
    m_windowThreadId = GetThreadId(m_windowThread.native_handle());

    const DWORD waitResult = WaitForSingleObject(m_readyEvent, 5000);
    CloseHandle(m_readyEvent);
    m_readyEvent = nullptr;

    if (waitResult != WAIT_OBJECT_0 || m_hwnd == nullptr) {
        Logger::Error(L"StartMenuWindow::Start: window thread did not become ready");
        Stop();
        return false;
    }

    Logger::Info(L"StartMenuWindow started");
    return true;
}

void StartMenuWindow::Stop() {
    if (!m_started.exchange(false)) {
        return;
    }

    m_stopRequested.store(true);
    if (m_windowThreadId != 0) {
        PostThreadMessageW(m_windowThreadId, WM_QUIT, 0, 0);
    }
    if (m_windowThread.joinable()) {
        m_windowThread.join();
    }

    m_iconCache.Clear();
    m_hwnd = nullptr;
    m_windowThreadId = 0;
    m_visible.store(false);
    m_searchProvider.reset();

    Logger::Info(L"StartMenuWindow stopped");
}

void StartMenuWindow::Toggle() {
    if (!m_started.load()) {
        if (!Start()) {
            return;
        }
    }

    if (m_windowThreadId == 0) {
        return;
    }

    if (m_visible.load()) {
        PostThreadMessageW(m_windowThreadId, kMsgHide, 0, 0);
    } else {
        PostThreadMessageW(m_windowThreadId, kMsgShow, 0, 0);
    }
}

bool StartMenuWindow::IsVisible() const {
    return m_visible.load();
}

void StartMenuWindow::RunWindowThread() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &StartMenuWindow::WindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClassName;

    const HINSTANCE instance = wc.hInstance;
    if (RegisterClassExW(&wc) == 0) {
        Logger::Error(L"StartMenuWindow: RegisterClassExW failed: {}", GetLastError());
        if (m_readyEvent != nullptr) {
            SetEvent(m_readyEvent);
        }
        return;
    }

    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kWindowClassName,
        L"CopySAB Start Menu",
        WS_POPUP,
        0, 0, 0, 0,
        nullptr,
        nullptr,
        instance,
        this);

    if (m_hwnd == nullptr) {
        Logger::Error(L"StartMenuWindow: CreateWindowExW failed: {}", GetLastError());
        UnregisterClassW(kWindowClassName, instance);
        if (m_readyEvent != nullptr) {
            SetEvent(m_readyEvent);
        }
        return;
    }

    m_dpi = GetWindowDpi(m_hwnd);
    if (m_readyEvent != nullptr) {
        SetEvent(m_readyEvent);
    }

    MSG msg{};
    while (!m_stopRequested.load()) {
        const BOOL gotMessage = GetMessageW(&msg, nullptr, 0, 0);
        if (gotMessage == -1) {
            Logger::Error(L"StartMenuWindow: GetMessageW failed: {}", GetLastError());
            break;
        }
        if (gotMessage == 0 || msg.message == WM_QUIT) {
            break;
        }
        if (msg.message == kMsgShow) {
            ShowMenu();
            continue;
        }
        if (msg.message == kMsgHide) {
            HideMenu();
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DestroyWindow(m_hwnd);
    UnregisterClassW(kWindowClassName, instance);
    m_hwnd = nullptr;
}

LRESULT CALLBACK StartMenuWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_CREATE) {
        const auto* const cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* const self = static_cast<StartMenuWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return 0;
    }

    auto* const self = reinterpret_cast<StartMenuWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) {
            self->HideMenu();
        }
        return 0;

    case WM_DPICHANGED: {
        const auto* const suggested = reinterpret_cast<const RECT*>(lParam);
        self->m_dpi = static_cast<int>(HIWORD(wParam));
        SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    }

    case WM_KEYDOWN:
        self->OnKeyDown(hwnd, wParam);
        return 0;

    case WM_CHAR:
        self->OnChar(hwnd, wParam);
        return 0;

    case WM_MOUSEMOVE:
        self->OnMouseMove(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_LBUTTONUP:
        self->OnLButtonUp(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_PAINT:
        self->OnPaint(hwnd);
        return 0;

    case WM_DESTROY:
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

void StartMenuWindow::ShowMenu() {
    if (m_hwnd == nullptr) {
        return;
    }

    LoadItems();
    BuildSearchIndex();

    m_searchText.clear();
    m_searchResults.clear();
    m_hotItem = -1;
    m_hotSide = -1;

    UpdatePosition();

    ShowWindow(m_hwnd, SW_SHOWNA);
    SetForegroundWindow(m_hwnd);
    InvalidateRect(m_hwnd, nullptr, TRUE);
    m_visible.store(true);
}

void StartMenuWindow::HideMenu() {
    if (m_hwnd == nullptr) {
        return;
    }
    ShowWindow(m_hwnd, SW_HIDE);
    m_visible.store(false);
}

void StartMenuWindow::UpdatePosition() {
    const RECT workArea = GetPrimaryMonitorWorkArea();
    const RECT startButton = GetTaskbarStartButtonRect();

    int pinnedCount = 0;
    int recentCount = 0;
    GetLeftItemCounts(pinnedCount, recentCount);

    LayoutRects layout = ComputeLayout(workArea, m_dpi, pinnedCount, recentCount);

    // Prefer positioning directly above the taskbar Start button.
    if (!IsEmptyRect(startButton)) {
        const int width = layout.menu.right - layout.menu.left;
        const int height = layout.menu.bottom - layout.menu.top;
        layout.menu.left = startButton.left;
        layout.menu.right = startButton.left + width;
        layout.menu.bottom = startButton.top;
        layout.menu.top = startButton.top - height;

        if (layout.menu.right > workArea.right) {
            const int overflow = layout.menu.right - workArea.right;
            layout.menu.left -= overflow;
            layout.menu.right -= overflow;
        }
        if (layout.menu.top < workArea.top) {
            layout.menu.top = workArea.top;
            layout.menu.bottom = workArea.top + height;
        }
        if (layout.menu.left < workArea.left) {
            layout.menu.left = workArea.left;
            layout.menu.right = workArea.left + width;
        }
    }

    SetWindowPos(m_hwnd, HWND_TOPMOST,
                 layout.menu.left, layout.menu.top,
                 layout.menu.right - layout.menu.left,
                 layout.menu.bottom - layout.menu.top,
                 SWP_SHOWWINDOW | SWP_FRAMECHANGED | SWP_NOACTIVATE);
}

void StartMenuWindow::LoadItems() {
    std::lock_guard lock(m_itemsMutex);
    m_pinnedItems = GetPinnedApps();
    m_recentItems = GetRecentApps(kMaxRecentCount);

    m_rightColumnItems.clear();
    for (const auto& link : kSystemLinks) {
        StartMenuItem item;
        item.name = link.first;
        item.path = link.second;
        m_rightColumnItems.push_back(std::move(item));
    }
}

void StartMenuWindow::BuildSearchIndex() {
    if (m_searchProvider != nullptr) {
        m_searchProvider->BuildIndex(DefaultSearchRoots());
    }
}

void StartMenuWindow::LaunchItem(const StartMenuItem& item) {
    LaunchPath(item.path, item.arguments);
}

void StartMenuWindow::LaunchPath(const std::wstring& path, const std::wstring& arguments) {
    if (path.empty()) {
        return;
    }

    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOZONECHECKS;
    sei.hwnd = m_hwnd;
    sei.lpVerb = L"open";
    sei.lpFile = path.c_str();
    sei.lpParameters = arguments.empty() ? nullptr : arguments.c_str();
    sei.nShow = SW_SHOWNORMAL;

    if (ShellExecuteExW(&sei) == FALSE) {
        Logger::Error(L"StartMenuWindow: ShellExecuteExW failed for '{}': {}", path, GetLastError());
    }

    HideMenu();
}

void StartMenuWindow::ShowPowerMenu() {
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }

    AppendMenuW(menu, MF_STRING, 1, L"Shut down");
    AppendMenuW(menu, MF_STRING, 2, L"Restart");
    AppendMenuW(menu, MF_STRING, 3, L"Sleep");
    AppendMenuW(menu, MF_STRING, 4, L"Lock");
    AppendMenuW(menu, MF_STRING, 5, L"Sign out");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(m_hwnd);

    const UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_BOTTOMALIGN,
                                    pt.x, pt.y, 0, m_hwnd, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
    case 1: Shutdown(false); break;
    case 2: Shutdown(true); break;
    case 3: Sleep(); break;
    case 4: LockWorkstation_(); break;
    case 5: LogOff(); break;
    default: break;
    }

    HideMenu();
}

void StartMenuWindow::UpdateSearchResults() {
    {
        std::lock_guard lock(m_itemsMutex);
        if (m_searchProvider == nullptr || m_searchText.empty()) {
            m_searchResults.clear();
        } else {
            m_searchResults = m_searchProvider->Query(m_searchText, kMaxSearchResults);
        }
    }
    if (m_hwnd != nullptr) {
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void StartMenuWindow::OnKeyDown(HWND /*hwnd*/, WPARAM vk) {
    if (vk == VK_ESCAPE) {
        HideMenu();
        return;
    }

    if (vk == VK_RETURN) {
        StartMenuItem item;
        bool found = false;
        {
            std::lock_guard lock(m_itemsMutex);
            if (!m_searchResults.empty()) {
                item.name = m_searchResults[0].name;
                item.path = m_searchResults[0].path;
                found = true;
            } else if (!m_pinnedItems.empty()) {
                item = m_pinnedItems[0];
                found = true;
            }
        }
        if (found) {
            LaunchItem(item);
        }
        return;
    }

    if (vk == VK_BACK) {
        if (!m_searchText.empty()) {
            m_searchText.pop_back();
            UpdateSearchResults();
        }
        return;
    }
}

void StartMenuWindow::OnChar(HWND /*hwnd*/, WPARAM ch) {
    if (ch >= 32 && ch < 0x10000) {
        m_searchText.push_back(static_cast<wchar_t>(ch));
        UpdateSearchResults();
    }
}

void StartMenuWindow::OnMouseMove(HWND hwnd, int x, int y) {
    RECT clientRect{};
    GetClientRect(hwnd, &clientRect);

    int pinnedCount = 0;
    int recentCount = 0;
    GetLeftItemCounts(pinnedCount, recentCount);

    const LayoutRects layout = ComputeLayout(clientRect, m_dpi, pinnedCount, recentCount);

    const int leftHit = HitTestItem(layout.leftItems, x, y);
    if (leftHit >= 0) {
        if (m_hotSide != 0 || m_hotItem != leftHit) {
            m_hotSide = 0;
            m_hotItem = leftHit;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return;
    }

    const int rightHit = HitTestItem(layout.rightItems, x, y);
    if (rightHit >= 0) {
        if (m_hotSide != 1 || m_hotItem != rightHit) {
            m_hotSide = 1;
            m_hotItem = rightHit;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return;
    }

    if (x >= layout.powerButton.left && x < layout.powerButton.right &&
        y >= layout.powerButton.top && y < layout.powerButton.bottom) {
        if (m_hotSide != 2) {
            m_hotSide = 2;
            m_hotItem = 0;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return;
    }

    if (m_hotSide != -1) {
        m_hotSide = -1;
        m_hotItem = -1;
        InvalidateRect(hwnd, nullptr, TRUE);
    }
}

void StartMenuWindow::OnLButtonUp(HWND hwnd, int x, int y) {
    RECT clientRect{};
    GetClientRect(hwnd, &clientRect);

    int pinnedCount = 0;
    int recentCount = 0;
    GetLeftItemCounts(pinnedCount, recentCount);

    const LayoutRects layout = ComputeLayout(clientRect, m_dpi, pinnedCount, recentCount);

    const int leftHit = HitTestItem(layout.leftItems, x, y);
    if (leftHit >= 0) {
        StartMenuItem item;
        bool found = false;
        {
            std::lock_guard lock(m_itemsMutex);
            const size_t hit = static_cast<size_t>(leftHit);
            if (!m_searchText.empty()) {
                if (hit < m_searchResults.size()) {
                    item.name = m_searchResults[hit].name;
                    item.path = m_searchResults[hit].path;
                    found = true;
                }
            } else if (hit < m_pinnedItems.size()) {
                item = m_pinnedItems[hit];
                found = true;
            } else {
                const size_t separatorOffset = (m_pinnedItems.empty() ? 0 : 1);
                const size_t recentIndex = hit - m_pinnedItems.size() - separatorOffset;
                if (recentIndex < m_recentItems.size()) {
                    item = m_recentItems[recentIndex];
                    found = true;
                }
            }
        }
        if (found) {
            LaunchItem(item);
        }
        return;
    }

    const int rightHit = HitTestItem(layout.rightItems, x, y);
    if (rightHit >= 0) {
        StartMenuItem item;
        bool found = false;
        {
            std::lock_guard lock(m_itemsMutex);
            if (rightHit < static_cast<int>(m_rightColumnItems.size())) {
                item = m_rightColumnItems[static_cast<size_t>(rightHit)];
                found = true;
            }
        }
        if (found) {
            LaunchItem(item);
        }
        return;
    }

    if (x >= layout.powerButton.left && x < layout.powerButton.right &&
        y >= layout.powerButton.top && y < layout.powerButton.bottom) {
        ShowPowerMenu();
    }
}

void StartMenuWindow::OnPaint(HWND hwnd) {
    PAINTSTRUCT ps{};
    const HDC hdc = BeginPaint(hwnd, &ps);

    RECT clientRect{};
    GetClientRect(hwnd, &clientRect);

    int pinnedCount = 0;
    int recentCount = 0;
    GetLeftItemCounts(pinnedCount, recentCount);

    const ThemeColors colors = GetThemeColors(IsDarkMode());
    const LayoutRects layout = ComputeLayout(clientRect, m_dpi, pinnedCount, recentCount);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, clientRect.right, clientRect.bottom);
    HBITMAP oldBitmap = static_cast<HBITMAP>(SelectObject(memDC, memBitmap));

    auto Fill = [&memDC](const RECT& rc, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(memDC, &rc, brush);
        DeleteObject(brush);
    };

    auto Frame = [&memDC](const RECT& rc, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(color);
        FrameRect(memDC, &rc, brush);
        DeleteObject(brush);
    };

    Fill(clientRect, colors.menuBackground);
    Fill(layout.rightColumn, colors.rightColumnBackground);

    if (layout.separator.top != layout.separator.bottom) {
        Fill(layout.separator, colors.separator);
    }

    Fill(layout.searchBox, colors.searchBackground);
    Frame(layout.searchBox, colors.searchBorder);

    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, m_searchText.empty() ? colors.searchPrompt : colors.searchText);
    RECT searchTextRect = layout.searchBox;
    InflateRect(&searchTextRect, -layout.metrics.padding / 2, 0);
    const std::wstring displayText = m_searchText.empty() ? L"Type here to search" : m_searchText;
    DrawTextW(memDC, displayText.c_str(), static_cast<int>(displayText.size()), &searchTextRect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT powerButtonRect = layout.powerButton;
    Fill(powerButtonRect, colors.powerButtonBackground);
    SetTextColor(memDC, colors.powerButtonText);
    DrawTextW(memDC, L"Power", -1, &powerButtonRect,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    {
        std::lock_guard lock(m_itemsMutex);
        for (size_t i = 0; i < layout.leftItems.size(); ++i) {
            RECT rc = layout.leftItems[i];
            const bool hot = (m_hotSide == 0 && m_hotItem == static_cast<int>(i));
            if (hot) {
                Fill(rc, colors.itemHighlight);
            }

            std::wstring iconPath;
            std::wstring name;
            if (!m_searchText.empty() && i < m_searchResults.size()) {
                iconPath = m_searchResults[i].path;
                name = m_searchResults[i].name;
            } else if (i < m_pinnedItems.size()) {
                iconPath = m_pinnedItems[i].iconPath.empty() ? m_pinnedItems[i].path : m_pinnedItems[i].iconPath;
                name = m_pinnedItems[i].name;
            } else {
                const size_t separatorOffset = (m_pinnedItems.empty() ? 0 : 1);
                const size_t recentIndex = i - m_pinnedItems.size() - separatorOffset;
                if (recentIndex < m_recentItems.size()) {
                    iconPath = m_recentItems[recentIndex].iconPath.empty()
                                   ? m_recentItems[recentIndex].path
                                   : m_recentItems[recentIndex].iconPath;
                    name = m_recentItems[recentIndex].name;
                }
            }

            HICON icon = nullptr;
            if (!iconPath.empty()) {
                icon = m_iconCache.Get(iconPath, 0);
            }

            if (icon != nullptr) {
                DrawIconEx(memDC,
                           rc.left + layout.metrics.padding,
                           rc.top + (rc.bottom - rc.top - layout.metrics.iconSize) / 2,
                           icon,
                           layout.metrics.iconSize,
                           layout.metrics.iconSize,
                           0,
                           nullptr,
                           DI_NORMAL);
            }

            SetTextColor(memDC, hot ? colors.itemHighlightText : colors.itemText);
            RECT nameRect = rc;
            nameRect.left += layout.metrics.padding + layout.metrics.iconSize + layout.metrics.padding;
            nameRect.right -= layout.metrics.padding;
            DrawTextW(memDC, name.c_str(), static_cast<int>(name.size()), &nameRect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        for (size_t i = 0; i < layout.rightItems.size() && i < m_rightColumnItems.size(); ++i) {
            RECT rc = layout.rightItems[i];
            const bool hot = (m_hotSide == 1 && m_hotItem == static_cast<int>(i));
            if (hot) {
                Fill(rc, colors.itemHighlight);
            }
            SetTextColor(memDC, hot ? colors.itemHighlightText : colors.itemText);
            DrawTextW(memDC, m_rightColumnItems[i].name.c_str(), -1, &rc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    Frame(clientRect, colors.menuBorder);

    BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);

    EndPaint(hwnd, &ps);
}

bool StartMenuWindow::IsDarkMode() const {
    return QueryAppsUseDarkMode();
}

void StartMenuWindow::GetLeftItemCounts(int& pinnedCount, int& recentCount) {
    if (!m_searchText.empty()) {
        pinnedCount = 0;
        recentCount = static_cast<int>(m_searchResults.size());
        return;
    }

    std::lock_guard lock(m_itemsMutex);
    pinnedCount = static_cast<int>(m_pinnedItems.size());
    recentCount = static_cast<int>(m_recentItems.size());
}

} // namespace copysab
