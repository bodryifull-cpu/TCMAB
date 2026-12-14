#include "StartMenuModule.h"

#include "HookEngine.h"
#include "Logger.h"
#include "StartMenuInterception.h"
#include "StartMenuWindow.h"
#include "SymbolResolver.h"

#include <memory>
#include <mutex>

namespace copysab {

namespace {

std::mutex g_mutex;
std::unique_ptr<StartMenuWindow> g_window;
std::unique_ptr<StartMenuInterception> g_interception;
StartMenuSettings g_settings;
HookEngine* g_engine = nullptr;
bool g_initialized = false;
bool g_headlessMode = false;

class NullStartMenuWindow : public StartMenuWindow {
public:
    bool Start() override {
        return true;
    }

    void Stop() override {}

    void Toggle() override {}

    bool IsVisible() const override {
        return false;
    }
};

void ToggleStartMenuCallback(void* context) {
    if (context != nullptr) {
        static_cast<StartMenuWindow*>(context)->Toggle();
    }
}

bool StartWindow(StartMenuWindow& window) {
    if (!window.Start()) {
        Logger::Error(L"StartMenuModule: failed to start start menu window");
        return false;
    }
    return true;
}

bool StartInterception(HookEngine& engine, StartMenuWindow& window) {
    if (g_headlessMode) {
        return false;
    }

    auto interception = std::make_unique<StartMenuInterception>();
    if (!interception->Start(engine, &ToggleStartMenuCallback, &window)) {
        Logger::Warn(L"StartMenuModule: failed to start Win-key interception; menu remains accessible via Start button");
        return false;
    }

    g_interception = std::move(interception);
    return true;
}

void StopInterception(HookEngine& engine) {
    if (g_interception != nullptr) {
        g_interception->Stop(engine);
        g_interception.reset();
    }
}

bool ShouldHaveInterception(const StartMenuSettings& settings) {
    return settings.enabled && settings.interceptWinKey && !g_headlessMode;
}

} // namespace

void SetStartMenuModuleHeadlessForTests(bool headless) {
    std::lock_guard lock(g_mutex);
    g_headlessMode = headless;
}

bool InitializeStartMenuModule(HookEngine& engine,
                               SymbolResolver& /*symbols*/,
                               const StartMenuSettings& settings) {
    std::lock_guard lock(g_mutex);

    if (!settings.enabled) {
        Logger::Warn(L"StartMenuModule: initialization requested while disabled");
        return false;
    }

    if (g_initialized) {
        Logger::Info(L"StartMenuModule: already initialized");
        return true;
    }

    g_engine = &engine;

    if (g_headlessMode) {
        g_window = std::make_unique<NullStartMenuWindow>();
        Logger::Info(L"StartMenuModule: running in headless test mode");
    } else {
        g_window = std::make_unique<StartMenuWindow>();
    }

    if (!StartWindow(*g_window)) {
        g_window.reset();
        g_engine = nullptr;
        return false;
    }

    if (ShouldHaveInterception(settings)) {
        StartInterception(engine, *g_window);
    }

    g_settings = settings;
    g_initialized = true;
    Logger::Info(L"StartMenuModule: initialized (interception={})", g_interception != nullptr);
    return true;
}

void ShutdownStartMenuModule(HookEngine& engine) {
    std::lock_guard lock(g_mutex);

    if (!g_initialized) {
        return;
    }

    StopInterception(engine);

    if (g_window != nullptr) {
        g_window->Stop();
        g_window.reset();
    }

    g_engine = nullptr;
    g_initialized = false;
    Logger::Info(L"StartMenuModule: shutdown");
}

namespace {

bool ApplyStartMenuSettingsLocked(const StartMenuSettings& settings, HookEngine* engine) {
    g_settings = settings;

    if (!settings.enabled) {
        if (g_initialized && engine != nullptr) {
            g_mutex.unlock();
            ShutdownStartMenuModule(*engine);
            g_mutex.lock();
        }
        return true;
    }

    if (g_initialized && engine != nullptr) {
        const bool needsInterception = ShouldHaveInterception(settings);
        const bool hasInterception = g_interception != nullptr;

        if (needsInterception && !hasInterception) {
            StartInterception(*engine, *g_window);
        } else if (!needsInterception && hasInterception) {
            StopInterception(*engine);
        }

        return true;
    }

    if (engine != nullptr) {
        static SymbolResolver dummyResolver;
        g_mutex.unlock();
        const bool result = InitializeStartMenuModule(*engine, dummyResolver, settings);
        g_mutex.lock();
        return result;
    }

    Logger::Warn(L"StartMenuModule: ApplyStartMenuSettings called before initialization; cannot start without HookEngine");
    return false;
}

} // namespace

bool ApplyStartMenuSettings(HookEngine& engine, const StartMenuSettings& settings) {
    std::unique_lock lock(g_mutex);
    g_engine = &engine;
    return ApplyStartMenuSettingsLocked(settings, &engine);
}

bool ApplyStartMenuSettings(const StartMenuSettings& settings) {
    std::unique_lock lock(g_mutex);
    return ApplyStartMenuSettingsLocked(settings, g_engine);
}

bool IsStartMenuModuleActive() {
    std::lock_guard lock(g_mutex);
    return g_initialized;
}

} // namespace copysab
