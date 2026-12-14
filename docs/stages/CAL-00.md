# CAL-00 — Project Baseline & Documentation
Дата: 2026-12-14. Статус: ACCEPTED (владелец явно принял CAL-00 2026-12-14 и разрешил merge в main).
## Remote baseline
Репозиторий niQzaz/calendar, default main, public, исходный SHA ae2b85b84bdfc9dfefc532853d5be7854d4aa2bd, tree SHA 15921bfa95e22be69e2a43f15c9a50231e239d4b, commit stageD3Bstep1 от 2026-10-22 19:42:31 UTC. Parent 33c30882bd4a2abbd4096f60aa89ceafe0632cea. До создания ветки API вернул только main. История main: 27 коммитов по запросу per_page=30, initial f610b4b40b11ca5cd72f90a542adacfd3de1b716 (2026-09-16); phase B/C/D/E сентябрь, execution/NOW конец сентября, MVP3 Reschedule 2026-10-06, stageBactions 10-13, stageB1/stageC 10-14, stageD 10-16, D3b 10-22. Полный recursive tree не truncated; source inventory в ARCHITECTURE. В исходном дереве нет docs/, AGENTS.md, .github/workflows или QML. На момент первичного удалённого аудита рабочее дерево ноутбука было недоступно. Последующий вывод владельца ниже подтверждает чистый свежий clone main, но не состояние других возможных локальных копий.
## Первоначальное ограничение удалённой среды (историческое)
Контейнер Linux x86_64 Debian 13 trixie, CMake 3.31.6, GNU C++ 14.2.0. Не ноутбук владельца.
- git ls-remote https://github.com/niQzaz/calendar.git HEAD refs/heads/main: fatal: unable to access ... Could not resolve host: github.com. Исходники доступны по GitHub connector, полноценного локального checkout нет.
- command -v qmake6 и pkg-config --modversion Qt6Core не обнаружили Qt в доступных путях.
- Независимый минимальный CMake probe с project(CalendarQtProbe LANGUAGES CXX) и find_package(Qt6 REQUIRED COMPONENTS Widgets Sql) завершился exit 1: Could not find a package configuration file provided by "Qt6" with any of Qt6Config.cmake, qt6-config.cmake. Компилятор найден. Это проверка зависимости, НЕ конфигурация исходного проекта.
- GitHub Actions API для head_sha baseline вернул пустой список; исходный tree не содержит workflow. Нет доказательства CI pass.
- Полная конфигурация/сборка: NOT RUN; CTest: NOT RUN. Личное окружение, БД и настройки не изменялись.
## Локальная проверка владельцем — 2026-12-14, 23:32–23:34 UTC+03:00
Источник: предоставленный владельцем в чате вывод терминала; не независимый CI run. Свежий git clone завершился успешно; git status --short --branch: `## main...origin/main` без изменённых файлов, git log -1: ae2b85b stageD3Bstep1. Отдельный detached worktree создан от documentation commit 12c8ce8b25e33a1339e6a1d1ad7e363462454149; git rev-parse HEAD совпал. Diff от исходного main содержит только девять новых Markdown-файлов, поэтому код и тесты эквивалентны baseline.
Среда: Arch Linux (по контексту владельца), GNU C++ 16.2.1; точные версии Qt, CMake и kernel в предоставленном логе не указаны. Qt6 Widgets/Sql/Test доступны по успешной конфигурации и сборке. Debug, offscreen CTest.
Команды:
```fish
git status --short --branch
git log -1 --oneline
git fetch origin
git worktree add --detach ../calendar-cal00 origin/feat/cal-00-project-baseline
cd ../calendar-cal00
git rev-parse HEAD
cmake -S . -B build-cal -DCMAKE_BUILD_TYPE=Debug
and cmake --build build-cal --parallel
and ctest --test-dir build-cal -N
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal --output-on-failure
```
Configure: done (2.2s), Generate: done (0.1s). QtCalendarApp и все 5 test executables собраны. CTest discovery: Total Tests: 5. Последовательность fish and подтверждает успешность предшествующих команд; числовой exit последнего CTest отдельно не печатался, итог: 100% tests passed, 0 tests failed out of 5, 0.31 s. Приложение вручную не запускалось, личная БД не открывалась в ходе показанных команд; тестовый вывод не подтверждает GUI smoke или все функции. Отдельные Qt Test case totals не предоставлены — не подменять их числом suites.
Предупреждение компилятора в предоставленном логе: src/ui/EventDialog.cpp:99:32: warning: hex escape sequence out of range. Литерал `"Weekdays (Mon\\xE2\\x80\\x93Fri)"`: F входит в hex escape; исправить разделением строкового литерала либо локализацией в последующем этапе, не менять код CAL-00. Не блокирует исходную сборку.

## Тестовый инвентарь и локальные результаты
| Suite | Назначение | Результат |
|---|---|---|
| test_recurrence | Правила повторов | PASS, 0.01 s |
| test_execution | Статусы, NOW, расчёты | PASS, 0.02 s |
| test_event_manager | SQLite CRUD, execution, переносы, D3b, legacy | PASS, 0.16 s |
| test_reschedule_presets | Пресеты/границы суток | PASS, 0.02 s |
| test_pomodoro_timer | Таймер/часы, overtime/фазы | PASS, 0.09 s |
Всего зарегистрировано и выполнено 5 suites. Passed 5, failed 0, not run 0; индивидуальные Qt Test case totals неизвестны. Отдельные UI/CSV/платформенные suites в CMake не зарегистрированы. Qt Test опционален: его отсутствие может привести к 0 tests, это не pass.
## Приёмка
| Критерий | Статус |
|---|---|
| Remote baseline/history/tree | DONE |
| Локальное рабочее дерево | DONE (свежий clone, предоставленный вывод) |
| Сборка/все тесты | DONE (Arch Debug, 5/5 CTest suites) |
| Карта компонентов, SQLite, Widgets dependencies | DONE (статический обзор) |
| Документация/риски/QML migration | DONE |
| CAL-01 ТЗ | DONE |
| Отдельная ветка/коммит | DONE (12c8ce8, документационный diff) |
| Приёмка владельцем | ACCEPTED, 2026-12-14 |
## Закрытие gate
Обязательная техническая проверка baseline пройдена на Linux. Владелец явно принял этап и разрешил объединение в main; фактический merge подтверждается историей Git. Необязательное уточнение: при желании сохранить отдельные Qt Test totals, точные версии Qt/CMake и полный CTest verbose log. Windows/Android и GUI smoke не подтверждены, относятся к последующим этапам. Следующий этап — CAL-01 от принятого SHA. Историческое ограничение удалённого окружения сохраняется как запись аудита, но больше не блокирует CAL-00.
