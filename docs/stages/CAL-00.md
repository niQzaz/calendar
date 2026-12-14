# CAL-00 — Project Baseline & Documentation
Дата: 2026-12-14. Статус: BLOCKED (runtime evidence отсутствует; документация подготовлена).
## Remote baseline
Репозиторий niQzaz/calendar, default main, public, исходный SHA ae2b85b84bdfc9dfefc532853d5be7854d4aa2bd, tree SHA 15921bfa95e22be69e2a43f15c9a50231e239d4b, commit stageD3Bstep1 от 2026-10-22 19:42:31 UTC. Parent 33c30882bd4a2abbd4096f60aa89ceafe0632cea. До создания ветки API вернул только main. История main: 27 коммитов по запросу per_page=30, initial f610b4b40b11ca5cd72f90a542adacfd3de1b716 (2026-09-16); phase B/C/D/E сентябрь, execution/NOW конец сентября, MVP3 Reschedule 2026-10-06, stageBactions 10-13, stageB1/stageC 10-14, stageD 10-16, D3b 10-22. Полный recursive tree не truncated; source inventory в ARCHITECTURE. В исходном дереве нет docs/, AGENTS.md, .github/workflows или QML. Рабочее дерево на ноутбуке и незапушенные коммиты недоступны; удалённое дерево не доказывает clean local checkout.
## Выполненные фактические проверки
Контейнер Linux x86_64 Debian 13 trixie, CMake 3.31.6, GNU C++ 14.2.0. Не ноутбук владельца.
- git ls-remote https://github.com/niQzaz/calendar.git HEAD refs/heads/main: fatal: unable to access ... Could not resolve host: github.com. Исходники доступны по GitHub connector, полноценного локального checkout нет.
- command -v qmake6 и pkg-config --modversion Qt6Core не обнаружили Qt в доступных путях.
- Независимый минимальный CMake probe с project(CalendarQtProbe LANGUAGES CXX) и find_package(Qt6 REQUIRED COMPONENTS Widgets Sql) завершился exit 1: Could not find a package configuration file provided by "Qt6" with any of Qt6Config.cmake, qt6-config.cmake. Компилятор найден. Это проверка зависимости, НЕ конфигурация исходного проекта.
- GitHub Actions API для head_sha baseline вернул пустой список; исходный tree не содержит workflow. Нет доказательства CI pass.
- Полная конфигурация/сборка: NOT RUN; CTest: NOT RUN. Личное окружение, БД и настройки не изменялись.
## Статический тестовый инвентарь
| Suite | Назначение | Результат |
|---|---|---|
| test_recurrence | Правила повторов | NOT RUN |
| test_execution | Статусы, NOW, расчёты | NOT RUN |
| test_event_manager | SQLite CRUD, execution, переносы, D3b, legacy | NOT RUN |
| test_reschedule_presets | Пресеты/границы суток | NOT RUN |
| test_pomodoro_timer | Таймер/часы, overtime/фазы | NOT RUN |
Всего зарегистрировано 5 suites. Выполнено 0, passed 0, failed 0, not run 5; количество runtime test cases неизвестно. Отдельные UI/CSV/платформенные suites в CMake не зарегистрированы. Qt Test опционален: его отсутствие может привести к 0 tests, это не pass.
## Приёмка
| Критерий | Статус |
|---|---|
| Remote baseline/history/tree | DONE |
| Локальное рабочее дерево | BLOCKED |
| Сборка/все тесты | BLOCKED |
| Карта компонентов, SQLite, Widgets dependencies | DONE (статический обзор) |
| Документация/риски/QML migration | DONE |
| CAL-01 ТЗ | DONE |
| Отдельная ветка/коммит | проверить remote ref и diff при сдаче |
| Приёмка владельцем | PENDING |
## Закрытие gate
Владелец или доступный runner на Arch Linux должен выполнить инструкции AGENT_GUIDE на SHA baseline либо на документационной ветке с неизменённым кодом, зафиксировать local status отдельно, сохранить configure/build/ctest logs, убедиться в наличии 5 suites. Если исходная сборка не проходит — отдельный согласованный fix, не скрывать baseline failure. После evidence и приёмки — CAL-01. Не менять личную БД, ОС, исходники на CAL-00.
