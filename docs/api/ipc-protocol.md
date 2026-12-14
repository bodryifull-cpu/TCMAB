# Протокол IPC: CopySAB named pipe

## Общее

IPC используется для связи между GUI настроек (C# WPF) и ядром (`CopySAB.Core.dll` внутри `explorer.exe`).

- **Pipe name:** `\\.\pipe\CopySAB_v1`
- **Тип:** именованный канал (named pipe), сервер создаётся в ядре.
- **Кодировка строк:** UTF-8.
- **Права доступа:** только локальная система и администраторы (ACL с `SYSTEM`, `Administrators`).

## Фрейминг

Каждое сообщение состоит из двух частей:

1. **Заголовок:** 4 байта, little-endian unsigned int — длина JSON payload в байтах.
2. **Тело:** JSON payload длиной, указанной в заголовке.

```
[ length: 4 bytes LE ][ JSON payload: N bytes ]
```

Максимальный размер одного сообщения: 64 КБ.

## Базовая структура сообщения

```json
{
  "id": "uuid-string",
  "type": "GetConfig",
  "payload": { }
}
```

Поля:

- `id` — уникальный идентификатор запроса (UUID v4), копируется в ответ.
- `type` — тип сообщения.
- `payload` — специфичные для типа данные (может быть пустым объектом).

## Базовая структура ответа

```json
{
  "id": "uuid-string",
  "type": "GetConfigResponse",
  "success": true,
  "error": null,
  "payload": { }
}
```

Поля:

- `id` — идентификатор из запроса.
- `type` — тип ответа (`<RequestType>Response`).
- `success` — `true`/`false`.
- `error` — объект ошибки или `null`.
- `payload` — данные ответа.

## Типы сообщений

### GetConfig

Запрос текущей конфигурации.

**Запрос:**
```json
{
  "id": "...",
  "type": "GetConfig",
  "payload": {}
}
```

**Ответ:**
```json
{
  "id": "...",
  "type": "GetConfigResponse",
  "success": true,
  "error": null,
  "payload": {
    "config": { /* содержимое config.json */ }
  }
}
```

### SetConfig

Обновление конфигурации. Ядро валидирует входящий JSON и применяет изменения.

**Запрос:**
```json
{
  "id": "...",
  "type": "SetConfig",
  "payload": {
    "config": {
      "taskbar": { "position": "top", "combine": false, "labels": true },
      "startMenu": { "enabled": true, "style": "win7" },
      "explorer": { "classicContextMenu": true, "ribbon": true }
    }
  }
}
```

**Ответ:**
```json
{
  "id": "...",
  "type": "SetConfigResponse",
  "success": true,
  "error": null,
  "payload": {
    "appliedModules": ["taskbar", "startMenu"],
    "rejectedKeys": []
  }
}
```

### GetStatus

Запрос состояния ядра и модулей.

**Запрос:**
```json
{
  "id": "...",
  "type": "GetStatus",
  "payload": {}
}
```

**Ответ:**
```json
{
  "id": "...",
  "type": "GetStatusResponse",
  "success": true,
  "error": null,
  "payload": {
    "coreVersion": "0.1.0",
    "windowsBuild": "22631.XXXX",
    "modules": {
      "taskbar": { "enabled": true, "state": "active" },
      "startMenu": { "enabled": true, "state": "active" },
      "explorer": { "enabled": true, "state": "disabled", "lastError": "SYMBOL_NOT_FOUND" }
    }
  }
}
```

Состояния модуля (`state`):

- `active` — работает.
- `disabled` — отключён пользователем или из-за ошибки.
- `initializing` — идёт инициализация.

### RestartExplorer

Перезапуск `explorer.exe` по команде watchdog.

**Запрос:**
```json
{
  "id": "...",
  "type": "RestartExplorer",
  "payload": {
    "force": false
  }
}
```

**Ответ:**
```json
{
  "id": "...",
  "type": "RestartExplorerResponse",
  "success": true,
  "error": null,
  "payload": {
    "restarted": true
  }
}
```

### ModuleToggle

Включение/выключение отдельного модуля.

**Запрос:**
```json
{
  "id": "...",
  "type": "ModuleToggle",
  "payload": {
    "module": "taskbar",
    "enabled": false
  }
}
```

**Ответ:**
```json
{
  "id": "...",
  "type": "ModuleToggleResponse",
  "success": true,
  "error": null,
  "payload": {
    "module": "taskbar",
    "enabled": false,
    "state": "disabled"
  }
}
```

## Коды ошибок

| Код | Описание | Когда возникает |
|-----|----------|-----------------|
| `OK` | Нет ошибки | — |
| `PIPE_NOT_FOUND` | Ядро не отвечает | GUI не может подключиться к pipe |
| `TIMEOUT` | Превышен таймаут ожидания ответа | Ядро зависло или занято |
| `INVALID_REQUEST` | Некорректный JSON или отсутствует поле | Невалидный запрос |
| `VALIDATION_ERROR` | Конфиг не прошёл валидацию | `SetConfig` с неподдерживаемыми значениями |
| `MODULE_NOT_FOUND` | Указанный модуль не существует | `ModuleToggle` с неверным именем |
| `SYMBOL_NOT_FOUND` | Символ не найден | Модуль не смог разрешить адрес |
| `HOOK_FAILED` | Не удалось установить хук | Ошибка MinHook |
| `ACCESS_DENIED` | Недостаточно прав | ACL pipe отклонил соединение |
| `INTERNAL_ERROR` | Внутренняя ошибка ядра | Неизвестная ошибка |

## Структура ошибки

```json
{
  "code": "SYMBOL_NOT_FOUND",
  "message": "Symbol ?SetPosition@CTray@@... not found in explorer.exe",
  "module": "taskbar"
}
```

## Безопасность

- Pipe доступен только для `SYSTEM` и `Administrators`.
- Все входящие сообщения валидируются по JSON schema.
- Команды `RestartExplorer` и `ModuleToggle` требуют повышенных прав у GUI-процесса.

## Версионирование

Имя pipe включает версию протокола (`CopySAB_v1`). При несовместимых изменениях создаётся новый pipe (`CopySAB_v2`), старый поддерживается в течение одного мажорного релиза.

## Связанные документы

- ADR 001: Tech stack
- ADR 002: Hook engine
