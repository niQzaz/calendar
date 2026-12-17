# Roadmap — Life OS
Порядок предложен по зависимостям, не утверждённые сроки. Каждый этап — отдельная ветка, критерии, evidence и приёмка владельцем. Не начинать следующий функциональный этап до закрытия обязательных gate предыдущего.
| Этап | Результат / gate |
|---|---|
| CAL-00 | Baseline, документация, исходная сборка и пять тестовых suites. Linux Debug: 5/5 CTest suites PASS; ACCEPTED владельцем 2026-12-14. |
| CAL-01 | Технический прототип Qt Quick, SQLite, CMake, Linux/Windows/Android; ACCEPTED 2026-12-16, KEEP_QT_QUICK; остаточные проверки перенесены на CAL-10/12 с разрешения владельца. |
| CAL-02 | Общий Core / Sql, application façade, валидаторы, migration fixtures. Linux combined 9/9 PASS (2026-12-17); final default/platform gate and owner acceptance pending. |
| CAL-03 | Завершить D3b и сохранение Pomodoro-сессий; повторы, execution, транзакции и тесты legacy. |
| CAL-04 | Новый дизайн с нуля (макеты и дизайн-система согласованы владельцем до реализации), QML shell, NOW, русский интерфейс, темы; общий источник данных, Widgets fallback. Визуал CAL-01 не принят. |
| CAL-05 | Новая сетка Month/Week/Day в утверждённой дизайн-системе, drag/resize, пересечения, редактор, категории, CSV parity и минутная точность; отдельная визуальная приёмка. |
| CAL-06 | Задачи, проекты, цели, дедлайны, приоритеты, связи с календарём; схема согласована. |
| CAL-07 | Перепланирование без ИИ: свободные слоты, ограничения, preview, подтверждение, undo, тесты конфликтов. |
| CAL-08 | Аналитика: planned vs actual, категории, периоды, неполные данные, экспорт, тесты агрегации. |
| CAL-09 | Offline sync: протокол, идентификаторы, outbox, конфликты, tombstones, backup/restore, тест 2 устройств. |
| CAL-10 | Android: NOW, расписание, быстрые команды, таймер, lifecycle/permissions; Windows packaging parity; остаточные платформенные проверки CAL-01. |
| CAL-11 | Интеграция Linux/Hyprland/Caelestia и Windows, адаптеры уведомлений/shortcuts, graceful fallback. |
| CAL-12 | Release hardening: миграции на копиях, offline/restore, UX, platform matrix, licensing/redistribution review, документация, пользовательская приёмка. |
CAL-01 может выявить необходимость изменить порядок или стек; фиксировать ADR, не переписывать baseline задним числом. Никаких обещаний сроков или платных инфраструктурных зависимостей.
