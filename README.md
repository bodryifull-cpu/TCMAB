# CopySAB

Аналог StartAllBack — утилита кастомизации Windows 11/10, возвращающая классический вид панели задач, меню «Пуск» и Проводника.

> **Актуально на:** 2026-12-14. Этот README отражает состояние кода, а не планы.

## Статус фич

| Фича | Статус | Примечание |
|------|--------|------------|
| Инжекция `CopySAB.dll` в `explorer.exe` + `copysab-loader` CLI | ✅ Работает | Команды: `run`, `stop`, `status`, `install`, `uninstall` |
| Ядро: `Loader`, `Injector`, `PipeServer`, `Watchdog`, `Logger`, `ConfigManager` | ✅ Работает | IPC через `\\.\pipe\CopySAB_v1` |
| Hook-движок (`HookEngine`, `SymbolResolver`, `PatternScanner`) | ✅ Работает | Обёртка MinHook + `dbghelp` + pattern-сканнер |
| **Taskbar:** позиция панели через `StuckRects3` | ✅ Работает | Записывает байт позиции в реестр |
| **Taskbar:** DPI-метрики | ✅ Работает | `TaskbarMetrics` с масштабированием |
| **Taskbar:** `HookSpec`-каркас | 🚧 Каркас | Разрешение символов + fallback на pattern |
| **Taskbar:** `combineButtons`, `showLabels`, `smallButtons`, `classicTray` | 🚧 Заглушки | Детуры установлены, но пропускают вызовы без изменений; pattern'ы — placeholder'ы |
| **Start Menu:** окно в стиле Win7 | ✅ Работает | Собственный `HWND` с GDI-рендерингом, тёмная/светлая тема |
| **Start Menu:** перехват клавиши Win | ✅ Работает | `WH_KEYBOARD_LL` + конечный автомат; одиночное нажатие открывает/закрывает меню |
| **Start Menu:** JumpList / Recent | ✅ Работает | Читает `.lnk` из `Start Menu\Programs` и `%AppData%\Microsoft\Windows\Recent` |
| **Start Menu:** Search | ✅ Работает | Индекс по `CSIDL_PROGRAMS` / `CSIDL_COMMON_PROGRAMS` |
| **Start Menu:** PowerActions | ✅ Работает | Shutdown, Restart, Sleep, Lock, LogOff |
| **Start Menu:** клик по кнопке Пуск | ⬜ Не реализован | Открывается стоковое XAML-меню Windows 11 |
| **Explorer:** классическое контекстное меню | ✅ Работает | Через реестр `CLSID {86ca1aa0-34aa-4e8b-a509-50c905bae2a2}` |
| **Explorer:** hook-контекстное меню | 🚧 Заглушка | Символы не установлены, детур — stub |
| **Explorer:** классический ribbon | 🚧 Заглушка | Не реализован |
| **Settings GUI** (WPF, .NET 8) | 🚧 В разработке | Проект `src/settings/`, IPC-клиент `PipeClient` готов, не собирается CMake |
| **Updater** | 🚧 В разработке | Только парсинг SemVer (`VersionCompare`); манифест/скачивание/применение — не реализованы |
| **Installer** (WiX) | ⬜ План | Только `src/installer/README.md` |

## Требования

- Windows 10/11 x64.
- Visual Studio 2022 с workload **Desktop development with C++**.
- CMake 3.24+.
- .NET 8 SDK — если хотите собрать WPF-приложение настроек (`src/settings`).
- Права администратора для инжекции в `explorer.exe` и изменений реестра.

## Сборка

### C++ ядро + loader + тесты

```cmd
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Чтобы не собирать тесты:

```cmd
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCOPYSAB_BUILD_TESTS=OFF
cmake --build build --config Release
```

Артефакты:

- `build\src\core\Release\CopySAB.dll` — DLL, инжектируемая в `explorer.exe`.
- `build\src\loader\Release\copysab-loader.exe` — CLI-загрузчик.

### Приложение настроек (WPF)

```cmd
dotnet build src\settings\CopySAB.Settings.sln -c Release
```

> Проект настроек **не входит** в CMake-сборку и находится в активной разработке.

### Updater

`src/updater/` содержит `CMakeLists.txt`, но не подключён к корневой сборке. На текущий момент реализован только `VersionCompare.cpp` (парсинг SemVer); остальные исходники из `CMakeLists.txt` отсутствуют.

## Запуск на живой системе

> ⚠️ **Предупреждение:** CopySAB модифицирует `explorer.exe` и реестр Windows. Перед тестами на реальной машине сохраните работу. Рекомендуется запускать в изолированной виртуальной машине со снапшотом.

1. Соберите проект (`Release`).
2. Откройте **командную строку от имени администратора**.
3. Перейдите в каталог с артефактами:

```cmd
cd build\src\loader\Release
```

4. Проверьте статус:

```cmd
copysab-loader status
```

5. Запустите:

```cmd
copysab-loader run ..\..\..\core\Release\CopySAB.dll
```

или, если `CopySAB.dll` лежит рядом с `copysab-loader.exe`:

```cmd
copysab-loader run
```

6. Остановите и выгрузите DLL:

```cmd
copysab-loader stop
```

7. Автозагрузка (регистрация в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`):

```cmd
copysab-loader install ..\..\..\core\Release\CopySAB.dll
copysab-loader uninstall
```

### Что происходит при запуске

- `copysab-loader` находит `explorer.exe`, выделяет в нём память и удалённо вызывает `LoadLibraryW`.
- Затем вызывается экспорт `StartHook`, который в отдельном потоке запускает `Loader::Run`.
- `Loader` стартует named pipe, watchdog и инициализирует включённые модули.
- Конфиг читается из `%ProgramData%\CopySAB\config.json` (fallback — `%Temp%\CopySAB\config.json`).
- Изменение позиции панели задач и классического контекстного меню **требуют перезапуска Explorer** (через `RestartExplorer` по IPC, вручную или watchdog).

## Тесты

После сборки с `-DCOPYSAB_BUILD_TESTS=ON` (по умолчанию):

```cmd
ctest --test-dir build -C Release --output-on-failure
```

или напрямую:

```cmd
build\src\tests\Release\copysab_tests.exe
build\src\tests\Release\copysab_search_provider_tests.exe
build\src\tests\Release\copysab_startmenu_interception_tests.exe
```

На текущий момент проходит **84** теста (один тест `SymbolResolver.ResolveKnownKernel32Export` пропускается, т.к. требует символов ядра).

## Структура репозитория

```
.
├── CMakeLists.txt
├── README.md
├── LICENSE
├── docs/
│   ├── adr/
│   │   ├── README.md
│   │   ├── 001-tech-stack.md
│   │   ├── 002-hook-engine.md
│   │   └── 003-injection-method.md
│   ├── api/
│   │   └── ipc-protocol.md
│   ├── qa/
│   │   ├── acceptance-checklist.md
│   │   ├── live-test-checklist.md   ← этот документ
│   │   └── vm-lab.md
│   └── research/
│       └── explorer-symbols.md
├── src/
│   ├── core/          # Loader, Injector, PipeServer, Watchdog, Logger, ConfigManager
│   ├── hooking/       # HookEngine (MinHook), SymbolResolver (dbghelp), PatternScanner
│   ├── loader/        # copysab-loader CLI
│   ├── modules/
│   │   ├── taskbar/   # Метрики, HookSpec, позиция через StuckRects3
│   │   ├── startmenu/ # Окно Win7-стиля, перехват Win, JumpList, Search, PowerActions
│   │   └── explorer/  # Контекстное меню (реестр + hook-заглушка), ribbon-заглушка
│   ├── settings/      # WPF .NET 8 GUI + PipeClient (в разработке)
│   ├── updater/       # Заготовка сервиса обновлений, реализован только VersionCompare
│   ├── installer/     # README WiX-инсталлятора
│   └── tests/         # Юнит-тесты на googletest
└── .kimi-code/        # Плагин ECC, не входит в сборку
```

## Конфигурация

Файл `%ProgramData%\CopySAB\config.json`:

```json
{
  "taskbar": {
    "enabled": true,
    "combine_buttons": false,
    "show_labels": true,
    "taskbar_position": 0,
    "small_buttons": false,
    "classic_tray": false
  },
  "start_menu": {
    "enabled": true
  },
  "explorer": {
    "enabled": true
  }
}
```

- `taskbar_position`: `0` — снизу, `1` — сверху, `2` — слева, `3` — справа.
- Изменения можно применить через IPC (`SetConfig`), либо перезапустить `explorer.exe` вручную.

## Связанная документация

- `docs/api/ipc-protocol.md` — протокол named pipe.
- `docs/qa/live-test-checklist.md` — чеклист живого тестирования.
- `docs/qa/vm-lab.md` — подготовка VM-лаборатории.
- `docs/research/explorer-symbols.md` — символы и интерфейсы Windows shell.
- `docs/adr/` — архитектурные решения.
