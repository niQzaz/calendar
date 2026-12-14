# Roadmap — Life OS
Порядок предложен по зависимостям, не утверждённые сроки. Каждый этап — отдельная ветка, критерии, evidence и приёмка владельцем. Не начинать следующий функциональный этап до закрытия обязательных gate предыдущего.
| Этап | Результат / gate |
|---|---|
| CAL-00 | Baseline, документация, исходная сборка и пять тестовых suites. Linux Debug: 5/5 CTest suites PASS; REVIEW_REQUIRED, ожидается приёмка владельца. |
| CAL-01 | Технический прототип Qt Quick, SQLite, CMake, Linux/Windows/Android; decision record по стеку. |
| CAL-02 | Общий Core / Sql, application façade, валидаторы, regression parity Widgets; версионные migration fixtures. |
| CAL-03 | Завершить D3b и сохранение Pomodoro-сессий; повторы, execution, транзакции и тесты legacy. |
| CAL-04 | QML shell, NOW, русская локализация, темы; общий источник данных, Widgets fallback. |
| CAL-05 | Сетка Month/Week/Day, drag/resize, пересечения, редактор, категории, CSV parity и минутная точность. |
| CAL-06 | Задачи, проекты, цели, дедлайны, приоритеты, связи с календарём; схема согласована. |
| CAL-07 | Перепланирование без ИИ: свободные слоты, ограничения, preview, подтверждение, undo, тесты конфликтов. |
| CAL-08 | Аналитика: planned vs actual, категории, периоды, неполные данные, экспорт, тесты агрегации. |
| CAL-09 | Offline sync: протокол, идентификаторы, outbox, конфликты, tombstones, backup/restore, тест 2 устройств. |
| CAL-10 | Android: NOW, расписание, быстрые команды, таймер, lifecycle/permissions; Windows packaging parity. |
| CAL-11 | Интеграция Linux/Hyprland/Caelestia и Windows, адаптеры уведомлений/shortcuts, graceful fallback. |
| CAL-12 | Release hardening: миграции на копиях, offline/restore, UX, platform matrix, документация, пользовательская приёмка. |
CAL-01 может выявить необходимость изменить порядок или стек; фиксировать ADR, не переписывать baseline задним числом. Никаких обещаний сроков или платных инфраструктурных зависимостей.
