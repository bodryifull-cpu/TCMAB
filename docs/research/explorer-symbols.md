# Исследование: символы и интерфейсы Windows shell для CopySAB

## Дисклеймер

Конкретные имена символов, сигнатуры функций и смещения зависят от билда Windows. Этот документ — отправная точка для поиска. Перед каждым релизом необходимо проверять символы на целевых билдах через Microsoft Public Symbol Server. Любые адреса должны разрешаться динамически (см. ADR 002), а не зашиваться в код.

## Общий порядок работы с символами

1. Установить переменную окружения:
   ```cmd
   set _NT_SYMBOL_PATH=srv*C:\symbols*https://msdl.microsoft.com/download/symbols
   ```
2. Загрузить PDB для нужного модуля:
   ```cmd
   symchk /r C:\Windows\explorer.exe /s %_NT_SYMBOL_PATH%
   symchk /r C:\Windows\System32\twinui.pcshell.dll /s %_NT_SYMBOL_PATH%
   symchk /r C:\Windows\System32\shell32.dll /s %_NT_SYMBOL_PATH%
   symchk /r C:\Windows\System32\explorerframe.dll /s %_NT_SYMBOL_PATH%
   ```
3. Использовать `dbghelp` в коде:
   ```cpp
   SymInitialize(GetCurrentProcess(), L"srv*C:\\symbols*https://msdl.microsoft.com/download/symbols", FALSE);
   SymLoadModuleEx(GetCurrentProcess(), nullptr, L"explorer.exe", nullptr, base, size, nullptr, 0);
   SYMBOL_INFO* sym = ...;
   SymFromName(GetCurrentProcess(), "?Method@Class@@...", sym);
   ```
4. Альтернатива для ручного анализа: `x64dbg`, `WinDbg`, `dumpbin /headers`, ` pdbex`.

## Панель задач

### Целевые модули

| Модуль | ОС | Назначение |
|--------|-----|------------|
| `explorer.exe` | Win10/11 | Основная логика панели задач (`CTaskBand`, `CTaskListWnd`, `CTray`) |
| `twinui.pcshell.dll` | Win11 | Новая XAML-панель задач Windows 11 |
| `twinui.dll` | Win10/11 | UI-примитивы, обработка окон |
| `ShellChromeAPI.dll` | Win11 | API панели задач и меню Пуск |

### Ключевые символы/классы

| Фича | Класс/символ | Модуль | Примечание |
|------|--------------|--------|------------|
| Перенос панели (верх/лево/право/низ) | `CTray::SetAutoHide`, `CTray::_Position`, `TrayStuckRect` | `explorer.exe` | Реестр `StuckRects3` также влияет на позицию |
| Не объединять окна | `CTaskListWnd::_GroupButtons`, `CTaskBand::GroupButtons` | `explorer.exe` | Переключатель группировки |
| Подписи к кнопкам | `CTaskBtnGroup::SetText`, `CTaskListWnd::ButtonText` | `explorer.exe` | Связано с шириной кнопок |
| Размер значков | `CTaskListWnd::SetIconSize`, `CTray::SetButtonWidth` | `explorer.exe` | Маленькие/большие значки |
| Часы и трей | `TrayClockButton`, `CTrayNotify`, `CTrayClockWnd` | `explorer.exe` | Кастомизация отображения времени |
| Превью (thumbnails) | `CTaskThumbnailWnd`, `CTaskListWnd::_ShowLivePreview` | `explorer.exe` | Отключение/стиль превью |
| Win11 панель задач | `TaskbarFrame`, `TaskbarHost`, `ExperienceToggleSwitch` | `twinui.pcshell.dll` | Новые XAML-классы |

### Примечания

- В Windows 11 панель задач частично переписана на XAML и живёт в `twinui.pcshell.dll`. Это усложняет хуки по сравнению с Windows 10.
- Некоторые настройки позиции панели можно менять через реестр `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\StuckRects3` без хуков, но применяются только после перезапуска Explorer.

## Меню Пуск

### Целевые модули

| Модуль | ОС | Назначение |
|--------|-----|------------|
| `StartMenuExperienceHost.exe` | Win11 | XAML-меню Пуск Windows 11 |
| `explorer.exe` | Win10 | Меню Пуск внутри оболочки |
| `twinui.pcshell.dll` | Win11 | Компоненты меню Пуск |

### Подход

- В Win11 проще перехватить открытие меню Пуск (нажатие клавиши Win, клик по кнопке) и показать собственное классическое окно, чем модифицировать XAML-дерево внутри `StartMenuExperienceHost.exe`.
- Собственное окно реализуется как отдельный `HWND` с кастомным рендерингом/Win32-контролами, имитирующее стиль Win7/Win10.
- Для поиска программ используем `IShellFolder`, `IEnumIDList`, `SHGetDesktopFolder`, `IApplicationActivationManager`.

### Ключевые символы/интерфейсы

| Фича | Символ/интерфейс | Модуль | Примечание |
|------|------------------|--------|------------|
| Открытие меню Пуск | `StartMenuPressed`, `ToggleStartMenu`, `Shell_TrayWnd` | `explorer.exe` | Перехват горячей клавиши Win |
| Win11 XAML-меню | `StartMenuExperienceHost`, `StartDocked` | `StartMenuExperienceHost.exe` | Подавление стандартного окна |
| Перечень программ | `IShellFolder`, `IEnumIDList` | `shell32.dll` | Энумерация ярлыков из Start Menu |
| Поиск | `ISearchFolderItemFactory`, `SearchConnectorManager` | `shell32.dll` | Индексированный поиск |
| Пинning | `StartMenuPinningHelper`, `IStartMenuPin` | `shell32.dll` | Управление закреплёнными ярлыками |

## Проводник

### Целевые модули

| Модуль | ОС | Назначение |
|--------|-----|------------|
| `explorer.exe` | Win10/11 | Главное окно Проводника, фрейм |
| `shell32.dll` | Win10/11 | Контекстные меню, представления, диалоги |
| `explorerframe.dll` | Win10/11 | Риббон, командная панель |
| `comctl32.dll` | Win10/11 | Общие контролы, классические меню |

### Классическое контекстное меню

- Windows 11 показывает упрощённое контекстное меню по умолчанию; пункт «Показать дополнительные параметры» (`Show more options`) открывает классическое меню.
- Подход CopySAB: перехватить создание современного меню и сразу показывать классическое через `IContextMenu::QueryContextMenu` + `TrackPopupMenu`.

| Фича | Интерфейс/символ | Модуль | Примечание |
|------|------------------|--------|------------|
| Современное меню | `IExplorerCommand`, `IExplorerCommandState` | `shell32.dll` | Новая модель команд |
| Классическое меню | `IContextMenu`, `IContextMenu2`, `IContextMenu3` | `shell32.dll` | Legacy модель |
| Открытие меню | `CDefView::ContextMenu` | `shell32.dll` | Точка перехвата |
| Пункт «Показать дополнительные параметры» | `ShowMoreOptions` | `shell32.dll` | Идентификатор команды |

### Классический ribbon

- В Windows 10/11 по умолчанию используется упрощённая командная панель. Восстановление полноценного ribbon (как в Windows 7/8) требует перехвата инициализации `explorerframe.dll`.
- Альтернативный подход: предоставить собственную панель инструментов через `IExplorerBrowser` или дополнительный toolbar.

| Фича | Интерфейс/символ | Модуль | Примечание |
|------|------------------|--------|------------|
| Ribbon UI | `UIRibbonFramework`, `IUIFramework` | `explorerframe.dll` | COM-интерфейс ribbon |
| Командная панель | `CommandModule`, `CNscTree` | `shell32.dll` | Старые классы панели |
| Восстановление меню | `ShellViews`, `IFolderView` | `shell32.dll` | Переключение представлений |

## Сводная таблица

| Фича CopySAB | Целевые символы/интерфейсы | Основные DLL | Резерв (pattern) |
|--------------|---------------------------|--------------|------------------|
| Позиция панели задач | `CTray::_Position`, `StuckRects3` | `explorer.exe` | Реестр + сигнатура `_Position` |
| Не объединять окна | `CTaskListWnd::_GroupButtons` | `explorer.exe` | Сигнатура группировки |
| Подписи на кнопках | `CTaskBtnGroup::SetText` | `explorer.exe` | Сигнатура SetText |
| Маленькие значки | `CTaskListWnd::SetIconSize` | `explorer.exe` | Сигнатура SetIconSize |
| Классическое меню Пуск | `ToggleStartMenu`, собственное окно | `explorer.exe`, `StartMenuExperienceHost.exe` | Перехват Win-клавиши |
| Поиск программ | `IShellFolder`, `IEnumIDList` | `shell32.dll` | Не требуется |
| Классическое контекстное меню | `IContextMenu`, `IExplorerCommand` | `shell32.dll` | Сигнатура `CDefView::ContextMenu` |
| Ribbon Проводника | `UIRibbonFramework`, `IUIFramework` | `explorerframe.dll` | Сигнатура инициализации ribbon |
| Трей/часы | `TrayClockButton`, `CTrayNotify` | `explorer.exe` | Сигнатура часов |

## Инструменты для исследования

- **WinDbg Preview** — загрузка символов, поиск `x`/`ln`.
- **x64dbg** — интерактивный дизассемблер с поддержкой PDB.
- **IDA Pro / Ghidra** — статический анализ при отсутствии символов.
- **pdbex** — извлечение структур из PDB.
- **symchk** — массовая загрузка символов.

## Связанные документы

- ADR 002: Hook engine
- ADR 003: Injection method
- docs/api/ipc-protocol.md
