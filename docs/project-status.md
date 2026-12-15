# Статус проекта CopySAB

**Актуально на:** 2026-12-15  
**Версия ядра:** 0.1.0

> **Изменение скоупа (2026-12-15):** Windows 11 build 26300+ получила встроенный перенос панели задач, поэтому продукт сфокусирован на **классическом контекстном меню Проводника**. Модули `taskbar` и `start_menu` сохранены в коде как экспериментальный каркас, но **по умолчанию выключены** (`"enabled": false`).

## Сводка по фазам плана

| Фаза | Описание | Статус | Примечание |
|------|----------|--------|------------|
| 0 | Исследование и архитектура | ✅ Завершена | ADR 001–003, `docs/research/explorer-symbols.md` |
| 1 | Базовая инфраструктура ядра | ✅ Завершена | `Loader`, `Injector`, `PipeServer`, `Watchdog`, `Logger`, `ConfigManager` |
| 2 | Hook-движок | ✅ Завершена | `HookEngine` (MinHook), `SymbolResolver` (dbghelp), `PatternScanner`, `HookSpec` |
| 3 | Модуль панели задач | ⏸ Заморожен | Каркас готов; скоуп сужен — Windows 11 получила нативный перенос панели |
| 4 | Модуль меню «Пуск» | ⏸ Заморожен | Окно, перехват Win, JumpList, Search, PowerActions работают; выключен по умолчанию |
| 5 | Модуль Проводника | ✅ Основная фича | Классическое контекстное меню через реестр работает и проверено вживую; отключение откатывает ключ |
| 6 | Settings / Updater / Installer | ✅ Завершена | WPF Settings (13 тестов), Updater (WinHTTP+SHA256+Authenticode), WiX MSI (ICE-валидация, Active Setup) |
| 7 | QA и стабилизация | ✅ Завершена | 111 C++ тестов + 13 C# тестов зелёные; security-аудит и silent-failures аудит проведены, топ-5 фиксов применены; живой прогон на реальной машине |

## Живое тестирование (2026-12-14, Windows 11 build 26300.10251)

Проверено на реальной машине:

- Инъекция и выгрузка `CopySAB.dll` в/из `explorer.exe` без падений.
- IPC: `GetStatus`, `ModuleToggle` (с откатом реестра), `RestartExplorer` (реальный перезапуск через helper).
- Классическое контекстное меню активно после перезапуска Explorer (подтверждено визуально).
- Найдено и исправлено 6 багов (см. коммит `fix: six bugs found during live on-machine testing`).

## Статус модулей в коде

| Модуль | Включён по умолчанию | Функциональность |
|--------|----------------------|-------------------|
| `taskbar` | **Нет** | Каркас: метрики, HookSpec, запись позиции в StuckRects3 (игнорируется современными билдами Win11) |
| `startmenu` | **Нет** | Каркас: окно Win7-стиля, перехват Win, поиск, питание — работает, но выключен |
| `explorer` | **Да** | Классическое контекстное меню через реестр; отключение модуля откатывает ключ |

## Известные ограничения

- **Контекстное меню:** переключение требует перезапуска Explorer (особенность механизма CLSID-override). Hook-путь (без перезапуска) не активен — сигнатуры не подтверждены.
- **Панель задач / меню Пуск:** заморожены. PDB-символы для build 26300 не опубликованы на MS Symbol Server (проверено, 404); детальная карта в `docs/research/taskbar-symbols-26300.md`.
- **Ribbon Проводника:** не реализован.
- **Стабильность:** любая инжекция в `explorer.exe` рискованна. Watchdog перезапускает Explorer при его падении; защита от boot-loop останавливается после 5 перезапусков в окне 10 минут.
- **Updater:** установка обновлений за feature flag `allowInstall=false` по умолчанию; для production нужен EV-сертификат и заполнение `allowedThumbprints`.

## Что работает прямо сейчас

- `copysab-loader run/stop/status/install/uninstall` (с ограничением доверенных путей DLL).
- IPC `GetConfig`, `SetConfig`, `GetStatus`, `RestartExplorer`, `ModuleToggle`.
- Классическое контекстное меню Проводника (вкл/выкл + перезапуск Explorer, откат при выключении).
- Автоматический перезапуск `explorer.exe` watchdog'ом.
- Чтение/запись `%ProgramData%\CopySAB\config.json` с валидацией.
- WPF-настройщик, связанный с ядром по IPC.
- MSI-установщик с автозапуском через Active Setup.
- 111 юнит-тестов C++ + 13 тестов C#.

## Следующие шаги (если скоуп будет расширяться)

1. Pattern-scanning детуры панели задач по карте `docs/research/taskbar-symbols-26300.md` (RTTI/vtable для `TaskbarFrame::UpdateTaskbarLocation` в `Taskbar.View.dll`).
2. Hook клика по кнопке «Пуск» (в build 26300 это `StartMenu.dll`, не `twinui.pcshell.dll`).
3. Hook-путь контекстного меню (без перезапуска Explorer).
4. EV-подпись и продакшн-канал обновлений.

## Связанные документы

- `README.md`
- `docs/api/ipc-protocol.md`
- `docs/qa/live-test-checklist.md`
- `docs/qa/security-review.md`, `docs/qa/silent-failures.md`
- `docs/adr/README.md`
- `docs/research/explorer-symbols.md`, `docs/research/taskbar-symbols-26300.md`
