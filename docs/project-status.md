# Статус проекта CopySAB

**Актуально на:** 2026-12-14  
**Версия ядра:** 0.1.0

## Сводка по фазам плана

| Фаза | Описание | Статус | Примечание |
|------|----------|--------|------------|
| 0 | Исследование и архитектура | ✅ Завершена | ADR 001–003, `docs/research/explorer-symbols.md` |
| 1 | Базовая инфраструктура ядра | ✅ Завершена | `Loader`, `Injector`, `PipeServer`, `Watchdog`, `Logger`, `ConfigManager` |
| 2 | Hook-движок | ✅ Завершена | `HookEngine` (MinHook), `SymbolResolver` (dbghelp), `PatternScanner`, `HookSpec` |
| 3 | Модуль панели задач | 🚧 Частично | Позиция через `StuckRects3` и метрики работают; детуры — заглушки |
| 4 | Модуль меню «Пуск» | 🚧 В основном готов | Окно, перехват Win, JumpList, Search, PowerActions работают; клик по кнопке Пуск — не перехвачен |
| 5 | Модуль Проводника | 🚧 Частично | Классическое контекстное меню через реестр работает; hook-путь и ribbon — заглушки |
| 6 | Settings / Updater / Installer | 🚧 В разработке | WPF Settings с IPC-клиентом; Updater — только SemVer; Installer — план |
| 7 | QA и подготовка к релизу | 🚧 В процессе | 84 юнит-теста проходят, создан чеклист живого тестирования |

## Статус модулей в коде

| Модуль | Включён по умолчанию | Загружается | Функциональность на живой системе |
|--------|----------------------|-------------|-----------------------------------|
| `taskbar` | Да | Да | Записывает позицию в реестр; не применяет combine/labels/small/tray на лету |
| `startmenu` | Да | Да | Открывает окно по Win, поддерживает поиск/запуск/питание |
| `explorer` | Да | Да | Включает классическое контекстное меню через реестр; ribbon не реализован |

## Известные TODO в коде

Сгруппированы по модулям (актуальные `TODO` на 2026-12-14).

### `src/modules/taskbar`

- `TaskbarModule.cpp`:
  - Проверить маппинг UI-позиции ↔ байта `StuckRects3` на живой системе.
  - Перезапуск Explorer необходим для применения позиции.
  - Применять combine/labels/small/tray через установленные хуки после реализации и проверки детуров.
- `TaskbarPatterns.h`:
  - Все pattern'ы в файле — намеренно несовпадающие placeholder'ы.
- `TaskButtonHooks.cpp`:
  - Безопасная подмена `combineButtons` требует проверенной сигнатуры.
  - Безопасная модификация `showLabels` требует проверенной сигнатуры.
  - Безопасная модификация `smallButtons` требует проверенной сигнатуры.
- `TrayHooks.cpp`:
  - Безопасная модификация `classicTray` требует проверенной сигнатуры.

### `src/modules/startmenu`

- `StartMenuInterception.cpp`:
  - Установить hook клика по кнопке «Пуск» в `twinui.pcshell.dll` после проверки символа/индекса vtable на живой Windows 11.

### `src/modules/explorer`

- `ExplorerModule.cpp`:
  - Разрешать дополнительные модули (`explorer.exe`, `twinui.dll` и др.) по мере необходимости.
  - Реализовать тёмный режим для legacy-диалогов после идентификации целевых API.
  - Применять ribbon и настройки диалогов динамически после реализации.
- `ContextMenuHooks.cpp` / `ContextMenuHooks.h`:
  - Валидировать все сигнатуры и pattern'ы на живой Windows 11.
  - Заменить stub-детур на реальную маршрутизацию к классическому `IContextMenu`.
  - Включить hook-путь после подтверждения символов и сигнатур.
  - Удалять реальный детур при остановке.
- `RibbonHooks.cpp` / `RibbonHooks.h`:
  - Заменить stub на реальную инициализацию классического ribbon.
  - Включить после проверки символов и сигнатур на Windows 10/11.
  - Удалять реальные детуры при остановке.

## Известные ограничения

- **Панель задач:** реальные hook-детуры не применяют настройки `combineButtons`, `showLabels`, `smallButtons`, `classicTray`. Pattern'ы являются placeholder'ами и не совпадают с реальным кодом Windows.
- **Позиция панели задач:** изменяется только через реестр `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\StuckRects3`. Требуется перезапуск Explorer; соответствие байта позиции и UI-enum получено из исследований и ещё не верифицировано на всех билдах.
- **Меню «Пуск»:** перехватывается только клавиша Win. Клик по физической кнопке «Пуск» открывает стоковое XAML-меню Windows 11.
- **Поиск:** реализован простой файловый индекс по каталогам Programs. Нет интеграции с Windows Search, нет фонового обновления индекса.
- **Контекстное меню:** работает через реестровый трюк с `CLSID {86ca1aa0-34aa-4e8b-a509-50c905bae2a2}`. Переключение требует перезапуска Explorer. Hook-путь не активен.
- **Ribbon Проводника:** не реализован.
- **Updater:** в репозитории есть `CMakeLists.txt`, но к корневой сборке не подключён. Реализован только `VersionCompare.cpp` (парсинг SemVer). `UpdateManifest`, `UpdateChecker`, `UpdateDownloader`, `Updater` — пока пустые ссылки в CMake.
- **Settings GUI:** WPF-приложение (`src/settings/`) содержит IPC-клиент и модели, но не собирается в рамках CMake и находится в активной разработке.
- **Installer:** отсутствует. `src/installer/` содержит только `README.md`.
- **Стабильность:** любая инжекция в `explorer.exe` рискованна. Watchdog перезапускает Explorer при его падении, но при частых падениях защита boot-loop отключается после 5 перезапусков в окне 10 минут.

## Что работает прямо сейчас

- `copysab-loader run/stop/status/install/uninstall`.
- IPC `GetConfig`, `SetConfig`, `GetStatus`, `RestartExplorer`, `ModuleToggle`.
- Автоматический перезапуск `explorer.exe` watchdog'ом.
- Чтение/запись `%ProgramData%\CopySAB\config.json`.
- Окно классического меню «Пуск» с поиском, pinned/recent, системными ссылками и меню питания.
- Перехват одиночного нажатия Win без блокировки комбинаций Win+E/R/L.
- Включение классического контекстного меню через реестр (после перезапуска Explorer).
- Запись позиции панели задач в реестр (после перезапуска Explorer).
- 84 юнит-теста, включая `HookEngine`, `PatternScanner`, `ConfigManager`, `TaskbarMetrics`, `JumpListProvider`, `SearchProvider`, `PowerActions`, `StartMenuInterception` state machine, layout.

## Следующие шаги

1. Проверить и зафиксировать сигнатуры панели задач на Windows 11 23H2/24H2 и Windows 10 22H2.
2. Реализовать реальные детуры `TaskButtonHooks` и `TrayHooks` или заменить pattern'ы на рабочие.
3. Реализовать hook клика по кнопке «Пуск» (`twinui.pcshell.dll`).
4. Довести hook-путь контекстного меню до рабочего состояния либо отказаться от него в пользу реестрового метода.
5. Реализовать классический ribbon Проводника.
6. Добавить `src/updater` в сборку и реализовать недостающие компоненты.
7. Собрать MVP WPF Settings и связать его с `copysab-loader` / IPC.
8. Создать WiX MSI.
9. Прогнать `docs/qa/live-test-checklist.md` на VM-флоте.

## Связанные документы

- `README.md`
- `docs/api/ipc-protocol.md`
- `docs/qa/live-test-checklist.md`
- `docs/qa/vm-lab.md`
- `docs/adr/README.md`
- `docs/research/explorer-symbols.md`
