# CopySAB

Лёгкая утилита для Windows 11, возвращающая **классическое контекстное меню Проводника** (как в Windows 10 — без «Показать дополнительные параметры»).

> **Актуально на:** 2026-12-15. Этот README отражает состояние кода, а не планы.

## Скоуп продукта

CopySAB начинался как полный аналог StartAllBack (панель задач + меню Пуск + Проводник). После того как Windows 11 (build 26300+) получила встроенный перенос панели задач, продукт сфокусирован на одной фиче, которой в ОС нет: **классическом контекстном меню**.

- Модули `taskbar` и `start_menu` в коде присутствуют и собираются, но **по умолчанию выключены** (`"enabled": false` в дефолтном конфиге). Они — экспериментальный каркас на случай возврата к ним.
- По умолчанию активен только модуль `explorer`.

## Статус фич

| Фича | Статус | Примечание |
|------|--------|------------|
| Инжекция `CopySAB.dll` в `explorer.exe` + `copysab-loader` CLI | ✅ Проверено вживую | Команды: `run`, `stop`, `status`, `install`, `uninstall`; инъекция ограничена доверенными путями |
| Ядро: `Loader`, `Injector`, `PipeServer`, `Watchdog`, `Logger`, `ConfigManager` | ✅ Проверено вживую | IPC через `\\.\pipe\CopySAB_v1` (ACL, лимит фрейма 1 МБ) |
| **Explorer: классическое контекстное меню** | ✅ Проверено вживую | Реестр `HKCU\Software\Classes\CLSID\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\InprocServer32`; требует перезапуск Explorer; отключение модуля откатывает ключ |
| IPC `GetStatus` / `SetConfig` / `ModuleToggle` / `RestartExplorer` | ✅ Проверено вживую | `RestartExplorer` перезапускает Explorer через отдельный helper-процесс |
| **Settings GUI** (WPF, .NET 8) | ✅ Собран | `src/settings/`, MVVM, 13 xunit-тестов; подключается к ядру по IPC |
| **Updater** | ✅ Собран | WinHTTP (только HTTPS), SHA-256 (BCrypt), проверка Authenticode (WinVerifyTrust), установка за feature flag |
| **Installer** (WiX v4 MSI) | ✅ Собран | `src/installer/publish/CopySAB-0.1.0-x64.msi`, ICE-валидация, автозапуск через Active Setup |
| Hook-движок (`HookEngine`, `SymbolResolver`, `PatternScanner`) | ✅ Работает | Обёртка MinHook + `dbghelp` + pattern-сканнер |
| **Taskbar / Start Menu модули** | 🚧 Каркас, выключены по умолчанию | Детуры-заглушки; требуют реверса сигнатур под конкретный билд ОС |

## Требования

- Windows 10/11 x64.
- Visual Studio 2022 (Build Tools достаточно) с workload **Desktop development with C++**.
- CMake 3.24+.
- .NET 8 SDK — для сборки WPF-приложения настроек (`src/settings`).
- WiX v4 (`dotnet tool install -g wix`) — для сборки MSI.
- Права администратора для инжекции в `explorer.exe` и изменений реестра.

## Сборка

### C++ ядро + loader + тесты

```cmd
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Артефакты:

- `build\src\core\Release\CopySAB.dll` — DLL, инжектируемая в `explorer.exe`.
- `build\src\loader\Release\copysab-loader.exe` — CLI-загрузчик.

### Приложение настроек (WPF)

```cmd
dotnet build src\settings\CopySAB.Settings.sln -c Release
```

### MSI-установщик

```cmd
src\installer\build.cmd
```

Собирает `src\installer\publish\CopySAB-0.1.0-x64.msi` из Release-артефактов (WPF GUI включается автоматически, если собран).

## Запуск на живой системе

> ⚠️ **Предупреждение:** CopySAB модифицирует `explorer.exe` и реестр Windows. Перед тестами на реальной машине сохраните работу.

1. Соберите проект (`Release`).
2. Скопируйте `CopySAB.dll` рядом с `copysab-loader.exe` (инъекция разрешена только из доверенных директорий: папка loader'а или `%ProgramFiles%\CopySAB`).
3. Откройте **командную строку от имени администратора** и перейдите в каталог с артефактами.
4. Запустите и проверьте:

```cmd
copysab-loader run
copysab-loader status
```

5. Перезапустите Explorer, чтобы применить классическое контекстное меню:

```cmd
powershell -File tools\pipe-client.ps1 -Json "{\"id\":\"1\",\"type\":\"RestartExplorer\"}"
```

(ядро перезапускается вместе с Explorer — после перезапуска снова выполните `copysab-loader run`, либо используйте автозагрузку).

6. Остановка и выгрузка:

```cmd
copysab-loader stop
```

7. Автозагрузка (регистрация в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`):

```cmd
copysab-loader install
copysab-loader uninstall
```

## Тесты

```cmd
ctest --test-dir build -C Release --output-on-failure
dotnet test src\settings\CopySAB.Settings.sln -c Release
```

На текущий момент: **111** тестов C++ (googletest) и **13** тестов C# (xunit), все зелёные. Один тест `SymbolResolver.ResolveKnownKernel32Export` пропускается без доступа к символам ядра.

## Структура репозитория

```
.
├── CMakeLists.txt
├── README.md
├── LICENSE
├── docs/
│   ├── adr/         # 001 tech-stack, 002 hook-engine, 003 injection-method
│   ├── api/         # ipc-protocol.md
│   ├── qa/          # чеклисты приёмки, живого теста, security-аудит, silent-failures
│   ├── research/    # explorer-symbols.md, taskbar-symbols-26300.md
│   └── project-status.md
├── src/
│   ├── core/        # Loader, Injector, PipeServer, Watchdog, Logger, ConfigManager
│   ├── hooking/     # HookEngine (MinHook), SymbolResolver (dbghelp), PatternScanner
│   ├── loader/      # copysab-loader CLI
│   ├── modules/
│   │   ├── taskbar/   # каркас (выключен по умолчанию)
│   │   ├── startmenu/ # каркас: окно Win7-стиля, перехват Win (выключен по умолчанию)
│   │   └── explorer/  # классическое контекстное меню (основная фича)
│   ├── settings/    # WPF .NET 8 GUI + PipeClient
│   ├── updater/     # проверка/загрузка обновлений (WinHTTP + SHA-256 + Authenticode)
│   ├── installer/   # WiX v4 MSI
│   └── tests/       # юнит-тесты googletest
├── tools/           # testhost, pipe-client, symdump и другие утилиты исследования
└── .kimi-code/      # Плагин ECC, не входит в сборку
```

## Конфигурация

Файл `%ProgramData%\CopySAB\config.json` (создаётся автоматически с дефолтами):

```json
{
  "taskbar": {
    "enabled": false,
    "combine_buttons": false,
    "show_labels": true,
    "taskbar_position": 0,
    "small_buttons": false,
    "classic_tray": false
  },
  "start_menu": {
    "enabled": false
  },
  "explorer": {
    "enabled": true
  }
}
```

- Изменения применяются через IPC (`SetConfig`) или GUI-настройщик, либо перезапуском `explorer.exe`.
- `taskbar_position`: `0` — снизу, `1` — сверху, `2` — слева, `3` — справа (действует только если модуль taskbar включён; на современных билдах Windows 11 ОС игнорирует перенос панели через реестр).

## Связанная документация

- `docs/api/ipc-protocol.md` — протокол named pipe.
- `docs/qa/live-test-checklist.md` — чеклист живого тестирования.
- `docs/qa/security-review.md`, `docs/qa/silent-failures.md` — аудиты.
- `docs/research/taskbar-symbols-26300.md` — реверс панели задач build 26300.
- `docs/adr/` — архитектурные решения.
