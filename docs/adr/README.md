# Architecture Decision Records (ADR)

> Примечание: продукт переименован в TCMAB.

Этот каталог содержит архитектурные решения проекта TCMAB. Каждое ADR — это короткий документ, фиксирующий контекст, рассмотренные альтернативы, принятое решение и его последствия.

## Индекс

| № | Документ | Тема | Статус | Дата |
|---|----------|------|--------|------|
| 001 | [001-tech-stack.md](001-tech-stack.md) | Стек технологий (C++20, MinHook, dbghelp, WPF, WiX) | Accepted | 2026-12-13 |
| 002 | [002-hook-engine.md](002-hook-engine.md) | Движок перехвата: MinHook + PDB-символы + fail-safe | Accepted | 2026-12-13 |
| 003 | [003-injection-method.md](003-injection-method.md) | Способ загрузки в explorer.exe | Accepted | 2026-12-13 |

## Формат

Каждый ADR следует структуре:

- Title
- Status
- Date
- Context
- Decision
- Considered Alternatives
- Consequences
- Related Decisions

## Как добавить новое ADR

1. Выбрать следующий порядковый номер.
2. Скопировать структуру из существующего ADR.
3. Заполнить все разделы.
4. Обновить индекс в этом README.
5. Связать новое ADR с соответствующими документами в `docs/research/` и `docs/qa/`.
