# SQLite — baseline
Источник DDL: src/services/EventManager.cpp, конструктор; модели Event.h, Category.h, Execution.h. Это схема из кода, не результат чтения личной БД. Личная БД не открывалась.

## Таблицы
- events: id INTEGER PRIMARY KEY AUTOINCREMENT; title/date/start_time/end_time TEXT NOT NULL; description TEXT NULL; pomodoros_completed INTEGER NOT NULL DEFAULT 0; recurrence_type TEXT NOT NULL DEFAULT 'none'; recurrence_interval INTEGER NOT NULL DEFAULT 1; recurrence_end_date TEXT NULL; priority INTEGER NOT NULL DEFAULT 0; timezone TEXT NOT NULL DEFAULT ''; category_id INTEGER NULL.
- categories: id INTEGER PRIMARY KEY AUTOINCREMENT; name TEXT NOT NULL; color TEXT NOT NULL.
- event_executions: id INTEGER PRIMARY KEY AUTOINCREMENT; event_id INTEGER NOT NULL; occurrence_date TEXT NOT NULL; status TEXT NOT NULL DEFAULT 'planned'; actual_start/actual_end TEXT NULL; pomodoros_completed INTEGER NOT NULL DEFAULT 0 (новые базы D3b); UNIQUE(event_id, occurrence_date).
- recurrence_exceptions: id INTEGER PRIMARY KEY AUTOINCREMENT; event_id INTEGER NOT NULL; excluded_date TEXT NOT NULL; UNIQUE(event_id, excluded_date).
Нет объявленных FK в этих DDL; целостность поддерживается вручную в сервисе. categoryName/categoryColor получаются LEFT JOIN, не колонки events. Даты, время и timestamps в Qt ISODate TEXT. Шаблон повтора хранится один раз, occurrence вычисляется на дату. Типы: none, daily, weekdays, weekly, custom (интервал дней). Статусы: planned, running, completed, missed, postponed, cancelled; эффективный статус может вычисляться, не считать каждый из них обязательно сохранённым.
Перенос повторения использует исключение и отдельное событие; идентичность вхождения = event_id + occurrence_date. Проверки конфликтов редактирования/переходов — в EventManager/Execution; требуется сохранить семантику.
## Миграции
CREATE TABLE IF NOT EXISTS; PRAGMA table_info(events) и ALTER для отсутствующих семи колонок: pomodoros_completed, recurrence_type, recurrence_interval, recurrence_end_date, priority, timezone, category_id. Для event_executions только детекция наличия нового счётчика, без ALTER. Поэтому legacy база законно отличается от новой. Версионного migration registry в аудируемом конструкторе не обнаружено. Ошибки SQL преимущественно логируются.
QStandardPaths::AppDataLocation/calendar.db (README: обычно ~/.local/share/QtCalendarApp/calendar.db); QSettings отдельно. Путь не считать одинаковым на всех платформах.
## Целевые изменения (только предложения)
- Версионные атомарные миграции, проверка integrity_check, транзакции, индексы по измеренным запросам; резервная копия и восстановление сначала на фикстурах. Не удалять неизвестные поля.
- Исторический счётчик события сохранить как legacy aggregate; новый учёт привязать к occurrence/session. Не угадывать распределение старых Pomodoro.
- Стабильный UUID для sync с отображением legacy ID; отдельные сущности task, project, goal, time session и связи только после согласования. Плановое и фактическое время не смешивать; политика UTC/zone/local date и DST должна быть явной.
- Для sync определить revision, op_id, device_id, tombstone, outbox; транзакционно фиксировать запись и изменение. Конфликт не должен молча уничтожать данные. Не синхронизировать файл SQLite как объект.
- Тесты: новая/старая схема, повторный запуск migration, rollback при ошибке, неизвестные данные, счётчики, переносы, удаление, восстановление, DST. Все на :memory: или временных synthetic DB; никогда на личной.
