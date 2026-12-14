# CAL-01 — Technical feasibility / Qt Quick prototype
Статус: BLOCKED по runtime verification; начальная реализация подготовлена, фактическая сборка/смоук/платформенная матрица ожидаются. Предусловие: CAL-00 runtime baseline пройден на Arch Linux (5/5 CTest suites), владелец принял CAL-00 и разрешил начать CAL-01; исключения согласовываются отдельно. Ветка feat/cal-01-qt-quick-prototype от принятого SHA.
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
- Smoke проверяет fixture, исключение, overlap, команды и rejected duplicates, повторное открытие БД, persisted execution/counter и искусственные часы/пауза/suspend; регистрируется шестым CTest на desktop при Qt Test. Код пока не скомпилирован и не запущен. Временно изолированная БД удаляется после выхода; проверка перезапуска процесса как отдельный будущий сценарий. Таймер не пишет счётчики из UI; D3b остаётся вне scope.
- docs/adr/0001-ui-stack.md: предложенный ADR, без вымышленных замеров. prototype/README.md: команды. Windows/Android packaging и реальная Wayland проверка не выполнены.
- Ограничения: нет автоматического теста всех QML bindings/интеракций, ОС/lifecycle и touch; финальный выбор стека не принят.
