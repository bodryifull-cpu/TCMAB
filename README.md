# CopySAB

Лёгкая утилита для Windows 11, возвращающая **классическое контекстное меню Проводника** (как в Windows 10 — без «Показать дополнительные параметры»).

> **Актуально на:** 2026-12-15. Этот README отражает состояние кода, а не планы.

## Быстрая установка

1. Скачайте `CopySAB-0.1.0-x64.msi` из [Releases](https://github.com/имя-репозитория/CopySAB/releases).
2. Запустите MSI и завершите установку.
3. Перезапустите Проводник:
   - нажмите кнопку **«Перезапустить Explorer»** в GUI CopySAB, либо
   - выполните в командной строке от имени администратора:
     ```cmd
     copysab-loader run
     powershell -File tools\pipe-client.ps1 -Json "{\"id\":\"1\",\"type\":\"RestartExplorer\"}"
     ```
   - или просто выйдите из системы и снова войдите.
4. Кликните правой кнопкой мыши по файлу или рабочему столу — появится классическое меню.

> Для продвинутых: сборка из исходников описана в разделе [Сборка](#сборка).

## Скриншоты

<!-- TODO: автор добавит скриншоты перед публикацией -->

- **Классическое контекстное меню:** TODO
- **Окно настроек CopySAB:** TODO
- **О процекте / updater:** TODO

## Поддерживаемые версии

| ОС | Версия | Примечание |
|----|--------|------------|
| Windows 11 | 21H2 и новее, включая **26H2 build 26300+** | Для 26H2 блокируются два CLSID, см. [`docs/research/context-menu-clsids.md`](docs/research/context-menu-clsids.md) |
| Windows 10 | 22H2 | Реестровый механизм совместим с классическим меню по умолчанию |
| Архитектура | x64 | ARM64 не поддерживается |

## Статус фич

| Фича | Статус | Примечание |
|------|--------|------------|
| Инжекция `CopySAB.dll` в `explorer.exe` + `copysab-loader` CLI | ✅ Проверено вживую | Команды: `run`, `stop`, `status`, `install`, `uninstall`; инъекция ограничена доверенными путями |
| Ядро: `Loader`, `Injector`, `PipeServer`, `Watchdog`, `Logger`, `ConfigManager` | ✅ Проверено вживую | IPC через `\\.\pipe\CopySAB_v1` (ACL, лимит фрейма 1 МБ) |
| **Explorer: классическое контекстное меню** | ✅ Проверено вживую | Блокировка CLSID через пустой `InprocServer32`; требует перезапуска Explorer; отключение модуля откатывает ключи |
| IPC `GetStatus` / `SetConfig` / `ModuleToggle` / `RestartExplorer` | ✅ Проверено вживую | `RestartExplorer` перезапускает Explorer через отдельный helper-процесс |
| **Settings GUI** (WPF, .NET 8) | ✅ Собран | `src/settings/`, MVVM, 10 xunit-тестов; подключается к ядру по IPC |
| **Updater** | ✅ Собран | WinHTTP (только HTTPS), SHA-256 (BCrypt), проверка Authenticode (WinVerifyTrust), установка за feature flag |
| **Installer** (WiX v4 MSI) | ✅ Собран | `src/installer/publish/CopySAB-0.1.0-x64.msi`, ICE-валидация, автозапуск через Active Setup |
| Hook-движок (`HookEngine`, `SymbolResolver`, `PatternScanner`) | ✅ Работает | Обёртка MinHook + `dbghelp` + pattern-сканнер |

## Требования для сборки

- Windows 10/11 x64.
- Visual Studio 2022 (Build Tools достаточно) с workload **Desktop development with C++**.
- CMake 3.24+.
- .NET 8 SDK — для сборки WPF-приложения настроек (`src/settings`).
- WiX v4 (`dotnet tool install -g wix --version 4.0.6`) — для сборки MSI.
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

После установки MSI CopySAB запускается автоматически через Active Setup при следующем входе пользователя. Для немедленного применения:

1. Откройте командную строку от имени администратора.
2. Перейдите в `C:\Program Files\CopySAB\`.
3. Запустите loader и перезапустите Explorer:

   ```cmd
   copysab-loader run
   copysab-loader status
   powershell -File tools\pipe-client.ps1 -Json "{\"id\":\"1\",\"type\":\"RestartExplorer\"}"
   ```

4. Остановка и выгрузка:

   ```cmd
   copysab-loader stop
   ```

5. Автозагрузка (регистрация в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`):

   ```cmd
   copysab-loader install
   copysab-loader uninstall
   ```

## Удаление

### Способ 1: через «Приложения» Windows

Откройте **Параметры → Приложения → Установленные приложения**, найдите **CopySAB** и нажмите **Удалить**. Это полностью восстановит стоковое контекстное меню Windows 11.

### Способ 2: через командную строку

Если у вас остался файл MSI:

```cmd
msiexec /x src\installer\publish\CopySAB-0.1.0-x64.msi /qn /l*v C:\Temp\CopySAB_uninstall.log
```

Или по UpgradeCode:

```cmd
msiexec /x {0FC09149-EC64-4ECB-A42E-5EA2315B7CF8} /qn /l*v C:\Temp\CopySAB_uninstall.log
```

При удалении MSI:

- останавливает и выгружает `CopySAB.dll` из `explorer.exe`;
- удаляет файлы из `C:\Program Files\CopySAB\`;
- удаляет ключи Active Setup в `HKLM`;
- удаляет `HKCU` Run-ключ для пользователя, запустившего удаление.

## Тесты

```cmd
ctest --test-dir build -C Release --output-on-failure
dotnet test src\settings\CopySAB.Settings.sln -c Release
```

Запускайте оба набора; C++-тесты отображают своё актуальное количество при выполнении `ctest`. Один тест `SymbolResolver.ResolveKnownKernel32Export` пропускается без доступа к символам ядра.

## Структура репозитория

```
.
├── CMakeLists.txt
├── README.md
├── LICENSE
├── docs/
│   ├── adr/         # архитектурные решения
│   ├── api/         # ipc-protocol.md
│   ├── qa/          # чеклисты и аудиты
│   ├── research/    # исследовательские заметки
│   └── project-status.md
├── src/
│   ├── core/        # Loader, Injector, PipeServer, Watchdog, Logger, ConfigManager
│   ├── hooking/     # HookEngine (MinHook), SymbolResolver (dbghelp), PatternScanner
│   ├── loader/      # copysab-loader CLI
│   ├── modules/
│   │   └── explorer/  # классическое контекстное меню
│   ├── settings/    # WPF .NET 8 GUI + PipeClient
│   ├── updater/     # проверка/загрузка обновлений (WinHTTP + SHA-256 + Authenticode)
│   ├── installer/   # WiX v4 MSI
│   └── tests/       # юнит-тесты googletest
└── tools/           # testhost, pipe-client, get-crashes
```

## Конфигурация

Файл `%ProgramData%\CopySAB\config.json` (создаётся автоматически с дефолтами):

```json
{
  "explorer": {
    "enabled": true
  }
}
```

- Изменения применяются через IPC (`SetConfig`) или GUI-настройщик, либо перезапуском `explorer.exe`.

## Связанная документация

- [`docs/research/context-menu-clsids.md`](docs/research/context-menu-clsids.md) — как работает блокировка современного контекстного меню.
- [`docs/api/ipc-protocol.md`](docs/api/ipc-protocol.md) — протокол named pipe.
- [`docs/qa/live-test-checklist.md`](docs/qa/live-test-checklist.md) — чеклист живого тестирования.
- [`docs/qa/security-review.md`](docs/qa/security-review.md), [`docs/qa/silent-failures.md`](docs/qa/silent-failures.md) — аудиты.
- [`docs/adr/`](docs/adr/) — архитектурные решения.
- [`CHANGELOG.md`](CHANGELOG.md) — история изменений.
