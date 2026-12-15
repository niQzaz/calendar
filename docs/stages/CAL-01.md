# CAL-01 — Technical feasibility / Qt Quick prototype
Статус: ACCEPTED — 2026-12-16, владелец утвердил KEEP_QT_QUICK, перенос остаточных платформенных проверок на CAL-10/CAL-12 и merge в main.
## Цель
Проверить, что текущие C++ модели и SQLite работают с Qt Quick на целевых платформах без удаления Widgets. Не выбирать стек заранее окончательно.
## Scope и deliverables
1. Зафиксировать платформенную матрицу: Arch/Hyprland/Wayland, Windows (конкретный kit/compiler согласовать), Android (Qt kit, SDK/NDK/JDK, ABI, физическое устройство). Указать версии, лицензии/условия использования, зависимости, размеры артефактов. Не устанавливать системные зависимости без разрешения.
2. Сохранить QtCalendarApp и все пять suites. Добавить экспериментальный target CalendarQuickPrototype, включаемый явной CMake опцией (по умолчанию OFF); при OFF Qt Quick не обязателен. Предложение: Qt6 Core/Gui/Qml/Quick/QuickControls2/Sql, выбрать совместимую версию по фактическим kit. Использовать общий существующий Event/Execution/раскладку и EventManager, без копирования бизнес-логики; минимальный адаптер QAbstractListModel/QObject. Не делать большой рефакторинг в prototype.
3. Синтетическая временная SQLite БД: обычное событие, повтор, исключение, категория, execution, завершённый Pomodoro. Путь явно инъецируется; не открывать production DB. Read-only NOW + список дня; простая минутная временная сетка с пересечениями; одна безопасная команда Start/Complete на фикстуре; сигналы обновления; перезапуск и проверка сохранения.
4. Таймер: переиспользовать PomodoroTimer; проверка искусственных часов/паузы/сна в рамках процесса, зафиксировать ограничения kill/restart, Doze и OS notifications. Не внедрять постоянный фон или миграцию D3b в CAL-01.
5. QML UI: русские строки, адаптивность desktop/Android, базовые токены Theme, клавиатура/мышь/touch. Без сложных эффектов. Проверить QSQLITE packaging, отсутствие сети, старт, корректное отображение, работу на Wayland.
6. Smoke/test: baseline suites до/после, новый адаптер и fixture, проверка read/write/reopen, recurrence key, независимость от Widgets, отсутствие доступов к личной БД. Реальные platform smoke logs или точный blocker. Не выдавать emulator за физическое устройство.
7. Составить docs/adr/0001-ui-stack.md: Qt Quick vs сохранение Widgets/альтернативы, фактические замеры startup/memory/build, packaging, Android ограничения, поддержка C++ и миграционный бюджет. Решение KEEP_QT_QUICK / REVISE / REJECT с обоснованием. Согласовать с владельцем.
## Acceptance
- Default Widgets build не зависит от QML, 5 исходных suites проходят без ослабления. Prototype собирается и запускается на Linux; Windows и Android фактически проверены до окончательного выбора либо отдельно отмечены BLOCKED (без ложного подтверждения).
- На синтетической БД NOW/сетка/Start/Complete и reopen проходят офлайн; одни и те же domain rules, исходная БД не менялась.
- Отдельные замеры и логи на каждой доступной платформе, конкретные блокеры для недоступных. Не задавать произвольный performance SLA до замеров.
- ADR и миграционный план, отдельная ветка/коммит, без merge. Приёмка владельца обязательна.
## Out of scope
Полная миграция UI, sync, изменение личной SQLite, задачи/цели/проекты, AI, геймификация, OS конфиги, платные сервисы. D3b и persisted timer — отдельные последующие этапы.

## Начальная реализация CAL-01A
- Отдельный optional target CalendarQuickPrototype, default OFF, Qt >=6.5 только для прототипа; Widgets default ON, Android prototype-only вариант через CALENDAR_BUILD_WIDGETS=OFF.
- DemoController (QObject/QVariantList), Qt Quick NOW/день/пересечения/Start/Complete, временная БД и настройки, fixed demo clock. Используются исходные Event/Execution/EventManager/EventLayout/PomodoroTimer/AppSettings без изменения исходников.
- Smoke проверяет fixture, исключение, overlap, команды и rejected duplicates, повторное открытие БД, persisted execution/counter и искусственные часы/пауза/suspend; регистрируется шестым CTest на desktop при Qt Test. Первоначально код не был скомпилирован и запущен; результат локальной проверки зафиксирован ниже. Временно изолированная БД удаляется после выхода; проверка перезапуска процесса как отдельный будущий сценарий. Таймер не пишет счётчики из UI; D3b остаётся вне scope.
- docs/adr/0001-ui-stack.md: предложенный ADR, без вымышленных замеров. prototype/README.md: команды. Windows/Android packaging не выполнены; Linux GUI запущен, конкретный QPA backend пока не зафиксирован.
- Ограничения: нет автоматического теста всех QML bindings/интеракций, ОС/lifecycle и touch; финальный выбор стека не принят.

## CAL-01B — Linux verification
Источник: предоставленный владельцем вывод терминала и скриншот, не независимый CI run. Ветка feat/cal-01-qt-quick-prototype, ожидаемый исходный SHA 8dc59afd66d513bfa3b072438fb813e40a6a8a1c; git rev-parse HEAD в данном выводе отсутствует, точную привязку checkout подтвердить при следующем замере.
- Arch Linux; CMake 4.5.1; GNU C++ 16.2.1; Qt 6.12.1; qt6-base/qt6-declarative 6.12.1-1. Debug.
- Default Widgets configure/generate: 2.0s / 0.1s; build PASS, CTest offscreen 5/5 PASS, total 0.30s.
- Quick configure/generate: 2.7s / 0.2s; build PASS, оба targets собраны, CTest discovery 6. Quick CTest offscreen: 6/6 PASS, 0 failed, total 0.50s.
| Suite | Widgets, s | Quick, s |
|---|---:|---:|
| test_recurrence | 0.01 | 0.01 |
| test_execution | 0.02 | 0.02 |
| test_event_manager | 0.16 | 0.16 |
| test_reschedule_presets | 0.02 | 0.02 |
| test_pomodoro_timer | 0.10 | 0.09 |
| test_quick_prototype_smoke | — | 0.19 |
- Interactive startup log: CAL01 QML loaded; startup-to-first-events ms: 359 (один Debug sample, не время первого отрисованного кадра). Скриншот: NOW, current/next, две дорожки пересечений, событие 12:07–13:12, статус Running и сообщение «Начато», P:1 на завершённом событии, таймер 25:00. Это подтверждает видимый GUI, но не все ручные действия. QPA backend, touch, реальное отключение сети, полный manual checklist, процессный restart не проверены. Smoke прошёл на fixture, включая reopen в том же процессе, fake clock, duplicate transitions; не означает persisted timer или production database testing.
- Известное предупреждение EventDialog.cpp:99:32 hex escape sequence out of range присутствует в обеих сборках, унаследовано от baseline. Не исправлено в документационном коммите.
- UI замечания: мелкие подписи сетки, стандартный стиль кнопок, вертикальная компоновка/дублирующий список; финальный дизайн вне scope.
## CAL-01C — протокол gate
Зафиксировать SHA, git status, QPA backend (явный QT_QPA_PLATFORM=wayland), Release build с Widgets/Quick, повторить CTest 6/6; измерить 5 запусков --smoke в одинаковом окружении, elapsed wall time и peak RSS (/usr/bin/time -v или -f), размеры бинарников (не полный размер пакета). Отдельно проверить запуск Wayland и manual checklist. Не сравнивать smoke RSS с долгоживущим desktop Widgets как эквивалентные нагрузки. Затем Windows и Android kit/deploy/runtime, ADR остаётся PROPOSED. Никаких source changes или merge в этом evidence commit.

### CAL-01C — результаты 2026-12-15
Владелец предоставил terminal log и сообщил «Всё работает», в ручном чек-листе отмечены 8/8. Git HEAD 79d7c6ec6c7fdfa063dc0e32b8dc09886d8a4a56, fast-forward от 8dc59af, tracked changes не показаны; untracked build-cal01-base/ и build-cal01-quick/. Исходный код не менялся между Debug и Release. XDG_SESSION_TYPE=wayland.
- Release configure 2.6s, generate 0.2s, оба targets built; CTest 6/6 PASS, total 0.49s (recurrence 0.01, execution 0.02, event manager 0.15, presets 0.02, timer 0.09, Quick smoke 0.19 s).
- Явный QT_QPA_PLATFORM=wayland: GUI запущен, startup-to-first-events 335 ms, один sample. Manual 8/8 по отметкам владельца: запуск, выбор, Start, Complete, reopen, timer start, pause, reset. Не независимый CI и не test process restart/Android touch/network-off.
- Размеры Release binaries: QtCalendarApp 703392 bytes, CalendarQuickPrototype 400904 bytes. Не размер установочного пакета; функциональность неодинакова.
- Все 5 попыток benchmark не запустили приложение: /usr/bin/time отсутствует. RSS, elapsed smoke и статистика повторных startup не измерены. CAL-01C PARTIAL; fallback Python wait4 в README, без установки пакетов.
- Предупреждения Release: EventDialog.cpp:99 hex escape; CsvImporter.cpp:418 QList<QString>::removeAt inline -Wstringop-overflow в Qt qarraydataops.h:823. Причина второго не доказана; нужен анализ границ и regression CSV tests в отдельном этапе. Исходники не изменены.
- Добавлен узкий root /build-cal*/ ignore для локальных экспериментальных build dirs; не удаляет файлы.
### Далее
RSS benchmark закрыт по последующему evidence ниже; Windows native kit build/smoke/deployment (CAL-01D), Android kit/APK/lifecycle (CAL-01E), ADR (CAL-01F). До платформенных результатов или явного исключения владельца статус CAL-01 BLOCKED. 

### CAL-01C — завершение повторных замеров
Источник: предоставленный владельцем вывод терминала после fast-forward 79d7c6e → 2cce3cd2f66f50595aa9a423c196b479af864a48; предыдущий Release binary не пересобирался (между коммитами только документация и .gitignore). Python os.posix_spawn + os.wait4, Linux offscreen, Release, 5 последовательных запусков --smoke.
| Run | Startup-to-first-events ms | Peak RSS MiB | Elapsed s | Exit |
|---:|---:|---:|---:|---:|
| 1 | 190 | 73.52 | 0.311 | 0 |
| 2 | 187 | 73.32 | 0.291 | 0 |
| 3 | 186 | 73.34 | 0.286 | 0 |
| 4 | 175 | 73.54 | 0.270 | 0 |
| 5 | 181 | 73.88 | 0.280 | 0 |
| Mean | 183.8 | 73.52 | 0.2876 | — |
| Median | 186 | 73.52 | 0.286 | — |
Все 5 CAL01_SMOKE_PASS, exit 0; сообщения rejected running/completed — ожидаемые negative checks. RSS range 73.32–73.88 MiB, startup range 175–190 ms. Метрика peak RSS не steady-state, startup не first frame; offscreen не Wayland. Не экстраполировать на полный продукт. CAL-01C PASS. Предыдущая запись PARTIAL является исторической.
Уточнение ручной проверки: владелец сообщил «Всё работает», а отдельный экспорт восьми отметок не предоставлен; это общее пользовательское подтверждение, не независимый пошаговый журнал. Отдельный network-off тест и process restart не подтверждены.
### CAL-01D — Windows Verification (NEXT)
Протокол в prototype/README.md. Сначала инвентаризация уже установленных Qt/CMake/compiler; не устанавливать инструменты без разрешения. Нужен native Windows runner или компьютер владельца; Linux cross-build/WSL не заменяет Windows runtime. Default build 5/5, Quick build 6/6, native GUI, QSQLITE, deployment в чистый каталог, ручной smoke и измерения. На момент записи Windows не запускалась. CAL-01 остаётся BLOCKED до оставшихся gates или явно согласованного исключения; merge не выполнялся.

### CAL-01D — Windows verification: PARTIAL
2026-12-15, владелец сообщил: «На Windows всё работает, но визуал меня не устраивает, так что в дальнейшем его надо будет переработать по новой». Пользовательское подтверждение работоспособности на Windows получено. Отдельные build/CTest/deployment logs, SHA, kit/compiler/Qt versions, performance metrics и проверка запуска без SDK не предоставлены. Ранее git 2.56.1.windows.1 доступен, cmake не найден в PATH, Qt Creator установлен; последующий способ сборки не установлен. Не считать 5/5 или 6/6 на Windows подтверждёнными. CAL-01D runtime owner-reported PASS, полный gate PARTIAL.
### Требование владельца к дальнейшему UI
Визуал текущего технического прототипа не принят. CAL-04 и CAL-05 должны проектировать пользовательский интерфейс заново на основе сценариев владельца; сохранение текущей композиции, стандартных кнопок и оформления не требуется. Сохранить проверенные C++/SQLite сценарии и функциональный паритет; не переписывать ядро ради внешнего вида. До реализации согласовать макеты и дизайн-систему (Caelestia + удобство Notion Calendar, русский интерфейс); затем отдельная визуальная приёмка. CAL-01 не является дизайн-приёмкой. Android и окончательное ADR остаются открытыми.

### CAL-01E — Android preparation (IN PROGRESS)
Owner requested next stage; Windows full gate remains PARTIAL, no exception inferred. Android-only startup diagnostic invokes existing core smoke on independent temporary DB, destroys diagnostic controller, then initializes normal demo and loads QML. Log markers CAL01_ANDROID_CORE_SMOKE_PASS, CAL01_ANDROID_QML_READY and CAL01_ANDROID_STATE; failure returns 5 before UI. No desktop behavior, existing tests, production data or visual design changed. Protocol and kit-specific build steps added to prototype/README.md. Android kit/SDK/NDK/JDK availability and device ABI need confirmation; APK build, deploy, runtime, lifecycle, offline and measurements NOT RUN. Desktop prior evidence remains historical; Android-only conditional code not compiled in agent environment. CAL-01 remains BLOCKED on device evidence, remaining Windows checks/exception and ADR.

### CAL-01E — environment inventory (BLOCKED)
Owner-provided Arch Linux terminal output: OpenJDK 25.0.4, existing Android SDK with platforms android-36, android-36.1, android-37.0, command-line tools, build-tools, platform-tools and emulator directories. SDK ndk directory absent; ~/Qt absent (does not exclude kits elsewhere). ADB lists emulator-5554, ABI list x86_64,arm64-v8a, API 35. Physical device not connected in supplied log. Build-tools versions, actual Android Qt kit and matching host tools not confirmed. Next: locate/install matching Qt Android x86_64 kit and host tools, select NDK/JDK using exact kit metadata/Qt Creator setup. Qt 6.12 documentation snapshots disagree on NDK r27c vs r30; do not pin a version before kit selection. Reuse SDK, do not modify default Java or EGE Quest configuration. Android build, deploy and tests NOT RUN; no platform pass or merge.

### CAL-01E — результаты 2026-12-16
- Qt Android x86_64 and matching host gcc_64 6.12.1 installed via aqtinstall 3.3.0; JDK 21.0.13.1; NDK 30.0.16248370; Build Tools 37.0.0; Qt Creator 21.0.0. Command-line build used because IDE configuration was problematic.
- CMake Android x86_64 configure/generate PASS; C++ build reached androiddeployqt. Initial Gradle 9.5.1 packaging failed with lock protocol Expected 3, found 0 after battery discharge. Project cache backup alone insufficient; after version-specific transforms cache recovery owner supplied BUILD SUCCESSFUL in 44s, 35 tasks (33 executed, 2 up-to-date). Debug x86_64 APK built. Qt TaskTree installed afterward via aqtinstall; no separate rebuild log supplied.
- x86_64 APK incompatible with owner's phone; ARM64 build instructions provided. Owner subsequently reports «apk запускается, всё работает, можем продолжать». Physical Android runtime owner-reported PASS, ARM64 build/deploy inferred from sequence, exact ABI, SHA, device API, APK size, logcat and individual checks not supplied. Do not claim independently observed smoke markers. Emulator runtime not evidenced.
- Android feasibility confirmed by owner, full verification PARTIAL: detailed lifecycle/touch/offline measurements missing. Persistent process restart deliberately outside implemented disposable fixture; CAL-03/10 must address production recovery.
### CAL-01F — architecture recommendation
KEEP_QT_QUICK recommended, pending owner acceptance. Existing C++ models/services and SQLite reused on three target platforms; preserve Widgets fallback until parity. CAL-02 starts with shared library and regression checks, CAL-03 migration/timer, CAL-04/05 approved new design. See ADR. Remaining exceptions proposed for owner approval: Windows detailed tests/packaging/performance and Android individual device logs/offline/performance deferred to CAL-10/12; explicit offline verification also required before release, process-death recovery CAL-03/10. Licensing review required before distribution; no proprietary add-on assumed. No exception approval or merge inferred from general request to continue.

### Приёмка владельцем — 2026-12-16
Владелец явно принял CAL-01, KEEP_QT_QUICK и перенос остаточных платформенных проверок на CAL-10/CAL-12; разрешил merge в main и CAL-02A. Windows/Android остаются PARTIAL по полноте evidence, но не блокируют принятый CAL-01. CAL-10: native Windows CTest/deploy/DPI, Android ARM64 ABI/API/logcat, touch, lifecycle, APK size, platform performance. CAL-12: offline network-off, release platform matrix, licensing/redistribution and final regression. CAL-03/10: persisted timer and process-death recovery. Исключение не означает PASS непроведённых тестов и не отменяет Linux regression gate для CAL-02. Визуал не принят, CAL-04/05 redesign обязателен.
