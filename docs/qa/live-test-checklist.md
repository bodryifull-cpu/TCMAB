# Чеклист живого тестирования TCMAB

**Актуально на:** 2026-12-15  
**Цель:** проверить работу TCMAB на реальной Windows-системе с акцентом на инъекцию, контекстное меню Проводника, IPC, автозагрузку/удаление и полное восстановление системы.

> **Важно:** все операции выполнять на тестовой VM со снапшотом. Не нажимайте **Shut down** в меню питания, если VM не может быть быстро восстановлена. Для проверки питания используйте **Lock**, **Sleep**, **Restart** или **Sign out**.

## Окружение

- Windows 11 23H2/24H2 или Windows 10 22H2 x64.
- Права администратора.
- Собранные артефакты:
  - `build\src\core\Release\TCMAB.dll`
  - `build\src\loader\Release\tcmab-loader.exe`
- Baseline snapshot создан и готов к откату.

## 1. Инъекция и выгрузка DLL

- [ ] Выполнить `tcmab-loader status` — статус `not loaded`, код возврата `2`.
- [ ] Выполнить `tcmab-loader run` — загрузчик сообщает, что `TCMAB.dll` внедрена и `StartHook` вызван.
- [ ] Убедиться, что `TCMAB.dll` присутствует в адресном пространстве `explorer.exe` (Process Explorer / Process Hacker).
- [ ] Проверить логи в `%ProgramData%\TCMAB\logs` — нет критических ошибок инициализации.
- [ ] Выполнить `tcmab-loader status` — статус `LOADED`, код возврата `0`.
- [ ] Выполнить `tcmab-loader stop` — DLL выгружена, `status` снова `not loaded`.
- [ ] Повторно запустить `tcmab-loader run` — повторная инъекция проходит без падения Explorer.

## 2. Контекстное меню Проводника

> Модуль **explorer** включён по умолчанию. Изменение контекстного меню применяется через реестр и **требует перезапуска Explorer**.

- [ ] До включения: правый клик на рабочем столе показывает современное меню Windows 11 с пунктом «Показать дополнительные параметры».
- [ ] Запустить `tcmab-loader run` (explorer-модуль включён по умолчанию).
- [ ] Перезапустить Explorer:
  - через IPC `RestartExplorer`, либо
  - вручную: `taskkill /f /im explorer.exe` и запуск из Task Manager.
- [ ] Правый клик на рабочем столе — сразу показывается классическое контекстное меню (без «Show more options»).
- [ ] Правый клик внутри Проводника — классическое меню.
- [ ] Пункты меню (Копировать, Вставить, Свойства) работают.
- [ ] Отключить explorer-модуль через IPC `ModuleToggle` (`explorer`, `enabled: false`) или установить `"explorer": {"enabled": false}` в `config.json`.
- [ ] Перезапустить Explorer.
- [ ] Правый клик — современное меню Windows 11 возвращается.

## 3. IPC

- [ ] При запущенном ядре отправить запрос `GetStatus` через `tcmab-settings` (WPF) или тестовый pipe-клиент.
- [ ] В ответе присутствуют:
  - `coreVersion` — `"0.1.0"`.
  - `windowsBuild` — актуальная сборка ОС.
  - `uptimeSeconds` — время с запуска ядра.
  - `watchdogRestarts` — счётчик перезапусков.
  - `modules.explorer` — состояние `active`/`disabled`.
- [ ] Отправить `SetConfig` с изменением `"explorer": {"enabled": true}` — ядро возвращает `appliedModules`.
- [ ] Отправить `ModuleToggle` (`explorer`, `enabled: false`) — модуль отключается, `state` становится `disabled`.
- [ ] Отправить `RestartExplorer` — `explorer.exe` перезапускается, `watchdogRestarts` увеличивается.

## 4. Автозагрузка и удаление

- [ ] Выполнить `tcmab-loader install` — в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` появляется значение `TCMAB`.
- [ ] Выполнить `tcmab-loader uninstall` — значение удаляется.
- [ ] Выполнить `tcmab-loader stop` — DLL выгружена.
- [ ] Перезапустить Explorer вручную.
- [ ] Убедиться, что контекстное меню вернулось к стоковому виду Windows.
- [ ] При желании удалить `%ProgramData%\TCMAB` (конфиг и логи).

## 5. Восстановление после сбоя

- [ ] Если Explorer ушёл в цикл перезапусков: watchdog остановится после 5 перезапусков в течение 10 минут (boot-loop защита).
- [ ] Восстановить VM к baseline snapshot.

## Артефакты теста

- Логи из `%ProgramData%\TCMAB\logs`.
- Скриншоты контекстного меню.
- Вывод `tcmab-loader status` до/после.
- JSON-ответ `GetStatus`.

## Связанные документы

- `docs/api/ipc-protocol.md`
- `docs/qa/vm-lab.md`
- `docs/qa/acceptance-checklist.md`
- `docs/project-status.md`
