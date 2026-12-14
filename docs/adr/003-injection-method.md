# ADR 003: Способ загрузки в explorer.exe

## Title
Первичный метод инжекции: CreateRemoteThread + LoadLibrary из loader-процесса; proxy-DLL как опция позже

## Status
Accepted

## Date
2026-12-13

## Context
Ядро CopySAB должно работать внутри `explorer.exe`, поскольку именно там живёт панель задач, меню Пуск и большая часть логики Проводника. Существует несколько способов загрузки DLL в чужой процесс, каждый с разным уровнем привилегий, заметности для антивирусов и надёжности после обновлений Windows.

## Decision

### Первичный метод: CreateRemoteThread + LoadLibrary

- Отдельный loader-процесс (`CopySAB.Loader.exe`) с правами администратора открывает `explorer.exe` с `PROCESS_ALL_ACCESS`.
- Выделяет память в целевом процессе, записывает путь к `CopySAB.Core.dll`, создаёт удалённый поток с `LoadLibraryW`.
- После успешной загрузки DLL ядро самостоятельно инициализирует хуки в `DllMain` (ограниченно) и в явно вызываемой экспортированной функции `CopySAB_Initialize`.
- Watchdog-служба (`CopySAB.Watchdog.exe`) отслеживает жизнь `explorer.exe` и повторяет инжекцию после перезапуска оболочки.

### Почему не proxy-DLL как основа

- Proxy-DLL (например, подмена `dxgi.dll` рядом с `explorer.exe`) требует записи в системную директорию `%SystemRoot%` или рядом с `explorer.exe`, что ломается при крупных обновлениях Windows (Feature Updates перезаписывают системные файлы).
- Восстановление после обновления — дополнительная операция в установщике/Updater.
- Более заметна для SFC/Windows Defender из-за модификации системного каталога.
- Оставляем как опцию для будущего «portable» режима или обхода антивирусных ограничений.

## Considered Alternatives

### Proxy-DLL dxgi.dll рядом с explorer.exe

Подход ExplorerPatcher: создать `dxgi.dll` рядом с `explorer.exe`, который проксирует оригинальный системный `dxgi.dll` и загружает ядро. Работает без отдельного loader-процесса, но требует административных прав, ручного восстановления после обновлений и манипуляций с системным каталогом.

### AppInit_DLLs

Реестр `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Windows\AppInit_DLLs` автоматически загружает DLL в каждый процесс, использующий `user32.dll`. Отключён по умолчанию при включённом Secure Boot и требует ослабления политик. Не применим для распространённого ПО.

### Manual mapping / reflective DLL injection

Более скрытно, но значительно усложняет код, повышает риск ошибок при релокациях и импортах, и активно детектируется антивирусами как вредоносное поведение. Отклонено.

### Установка как расширение оболочки (shell extension)

Shell extensions загружаются в `explorer.exe`, но только в ответ на конкретные события (контекстные меню, превью). Они не дают постоянного контроля над панелью задач и меню Пуск.

## Consequences

- **Положительные:**
  - Нет модификации системных файлов и каталогов.
  - Инжектор легко обновляется и заменяется.
  - Watchdog может отслеживать состояние и перезапускать оболочку при необходимости.
  - Проще диагностировать: логи loader, IPC, watchdog в `%ProgramData%\CopySAB\logs`.

- **Отрицательные:**
  - `CreateRemoteThread` + `LoadLibrary` — классическая сигнатура инжекции, ловится антивирусами.
  - Необходимы права администратора.
  - Требуется обход Windows Defender и SmartScreen через EV-подпись, reputation building и allowlisting.
  - Возможны конфликты с другими инструментами кастомизации (ExplorerPatcher, StartAllBack), также использующими хуки.

## Митигации

1. **EV Code Signing Certificate** — подписывать `CopySAB.Loader.exe`, `CopySAB.Core.dll`, `CopySAB.Watchdog.exe` и MSI.
2. **Reputation building** — раздавать бета через ограниченный круг для накопления репутации в Microsoft SmartScreen.
3. **Allowlisting** — документировать порядок добавления исключений для корпоративных антивирусов.
4. **Telemetry без персональных данных** — только анонимные отчёты об ошибках и версии Windows.
5. **Open-source компоненты** — публикация ядра под лицензией снижает подозрительность (при соответствующей бизнес-модели).

## Risks

| Риск | Вероятность | Влияние | Митигация |
|------|-------------|---------|-----------|
| Антивирус удаляет/quarantines loader | Высокая | Высокое | EV-подпись, reputation, allowlisting |
| Обновление Windows меняет смещения/сигнатуры | Высокая | Среднее | Symbol Server + pattern fallback |
| Конфликт с ExplorerPatcher/StartAllBack | Средняя | Среднее | Detection + предупреждение пользователю |
| Падение explorer при ошибке хука | Низкая | Высокое | Fail-safe module disable, watchdog |

## Related Decisions

- ADR 001: Tech stack
- ADR 002: Hook engine
- docs/qa/acceptance-checklist.md
