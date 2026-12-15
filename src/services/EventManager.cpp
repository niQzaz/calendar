#include "EventManager.h"
#include "models/EventValidation.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>
#include <algorithm>

namespace {

// Все запросы этого класса используют одно и то же именованное
// соединение, чтобы не плодить лишние подключения к одному и тому же
// файлу базы (у Qt SQL соединения различаются по имени, а не по объекту).
const char *kConnectionName = "calendar_connection";

// SQLite не имеет типа enum - храним recurrence_type как текст.
QString recurrenceTypeToString(RecurrenceType type)
{
    switch (type) {
    case RecurrenceType::None: return QStringLiteral("none");
    case RecurrenceType::Daily: return QStringLiteral("daily");
    case RecurrenceType::Weekdays: return QStringLiteral("weekdays");
    case RecurrenceType::Weekly: return QStringLiteral("weekly");
    case RecurrenceType::Custom: return QStringLiteral("custom");
    }
    return QStringLiteral("none");
}

RecurrenceType recurrenceTypeFromString(const QString &value)
{
    if (value == QStringLiteral("daily")) return RecurrenceType::Daily;
    if (value == QStringLiteral("weekdays")) return RecurrenceType::Weekdays;
    if (value == QStringLiteral("weekly")) return RecurrenceType::Weekly;
    if (value == QStringLiteral("custom")) return RecurrenceType::Custom;
    return RecurrenceType::None;
}

// Путь к файлу БД для обычного (не тестового) использования - вынесен
// в отдельную функцию, чтобы конструктор по умолчанию мог просто передать
// его в EventManager(databasePath, connectionName), не дублируя логику.
QString defaultDatabaseFilePath()
{
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir); // на случай первого запуска - папки ещё нет
    return dataDir + "/calendar.db";
}

// QString() (default-constructed, "null"-строка) при bindValue() уходит
// в Qt SQL как SQL NULL, а не как пустая строка - причём NULL игнорирует
// "DEFAULT ''" колонки: DEFAULT применяется только когда колонка вообще
// не упомянута в запросе, а не когда в неё явно передан NULL. Колонка
// timezone объявлена NOT NULL, а поле Event::timezone не имеет явного
// инициализатора (значит остаётся null-строкой везде, где вызывающий код
// его не трогает - например, EventDialog и "простой" формат CSV никогда
// его не заполняют). Без этой нормализации addEvent()/updateEvent() для
// такого Event падали с "NOT NULL constraint failed: events.timezone".
QString nonNullTimezone(const QString &timezone)
{
    return timezone.isNull() ? QString(QLatin1String("")) : timezone;
}

// Собирает Event из текущей строки результата запроса.
// Работает и для SELECT *, и для SELECT с явным списком колонок -
// главное, чтобы в результате были колонки с этими именами.
Event eventFromQuery(const QSqlQuery &query)
{
    Event event;
    event.id = query.value("id").toInt();
    event.title = query.value("title").toString();
    event.date = QDate::fromString(query.value("date").toString(), Qt::ISODate);
    event.startTime = QTime::fromString(query.value("start_time").toString(), Qt::ISODate);
    event.endTime = QTime::fromString(query.value("end_time").toString(), Qt::ISODate);
    event.description = query.value("description").toString();
    event.pomodorosCompleted = query.value("pomodoros_completed").toInt();

    event.recurrenceType = recurrenceTypeFromString(query.value("recurrence_type").toString());
    event.recurrenceInterval = query.value("recurrence_interval").toInt();
    const QString endDateStr = query.value("recurrence_end_date").toString();
    if (!endDateStr.isEmpty())
        event.recurrenceEndDate = QDate::fromString(endDateStr, Qt::ISODate);

    event.priority = query.value("priority").toInt();
    event.timezone = query.value("timezone").toString();

    // category_id - настоящая колонка events, может быть SQL NULL ("без
    // категории"); category_name/category_color приходят только если
    // запрос делал LEFT JOIN с categories (см. eventsSelectWithCategoryJoin()
    // ниже) - если запрос JOIN не делал, оба поля просто останутся "".
    const QVariant categoryIdValue = query.value("category_id");
    event.categoryId = categoryIdValue.isNull() ? -1 : categoryIdValue.toInt();
    event.categoryName = query.value("category_name").toString();
    event.categoryColor = query.value("category_color").toString();

    return event;
}

// SQL-запрос "SELECT ... FROM events" с LEFT JOIN на categories - нужен
// везде, где потом вызывается eventFromQuery() и важен цвет/имя категории
// (без JOIN category_name/category_color в eventFromQuery() просто
// останутся пустыми - событие отрисуется без цвета категории, не ошибка).
// К возвращаемой строке в местах использования дописывается WHERE/... .
QString eventsSelectWithCategoryJoin()
{
    return QStringLiteral(
        "SELECT events.*, categories.name AS category_name, categories.color AS category_color "
        "FROM events LEFT JOIN categories ON events.category_id = categories.id"
    );
}

} // namespace

EventManager::EventManager()
    : EventManager(defaultDatabaseFilePath(), QString::fromLatin1(kConnectionName))
{
}

EventManager::EventManager(const QString &databasePath, const QString &connectionName)
    : m_connectionName(connectionName)
{
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    db.setDatabaseName(databasePath);

    if (!db.open()) {
        qWarning() << "Failed to open database:" << db.lastError().text();
        return;
    }

    QSqlQuery query(db);
    const bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS events ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  title TEXT NOT NULL,"
        "  date TEXT NOT NULL,"
        "  start_time TEXT NOT NULL,"
        "  end_time TEXT NOT NULL,"
        "  description TEXT,"
        "  pomodoros_completed INTEGER NOT NULL DEFAULT 0,"
        "  recurrence_type TEXT NOT NULL DEFAULT 'none',"
        "  recurrence_interval INTEGER NOT NULL DEFAULT 1,"
        "  recurrence_end_date TEXT,"
        "  priority INTEGER NOT NULL DEFAULT 0,"
        "  timezone TEXT NOT NULL DEFAULT '',"
        "  category_id INTEGER"
        ")"
    );

    if (!ok)
        qWarning() << "Failed to create events table:" << query.lastError().text();

    // Отдельная таблица категорий (MVP2) - без FK-констрейнта, т.к. нигде
    // в этой схеме FK и так не используются; ссылочная целостность
    // поддерживается вручную в removeCategory().
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS categories ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL,"
        "  color TEXT NOT NULL"
        ")"
    )) {
        qWarning() << "Failed to create categories table:" << query.lastError().text();
    }

    // Execution (MVP 3.0) - по одной строке максимум на (event_id,
    // occurrence_date), см. models/Execution.h за подробным объяснением,
    // почему это отдельная таблица, а не колонки в events. Без FK -
    // та же причина, что и у categories; ссылочная целостность
    // поддерживается вручную в removeEvent() (см. ниже).
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS event_executions ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  event_id INTEGER NOT NULL,"
        "  occurrence_date TEXT NOT NULL,"
        "  status TEXT NOT NULL DEFAULT 'planned',"
        "  actual_start TEXT,"
        "  actual_end TEXT,"
        "  pomodoros_completed INTEGER NOT NULL DEFAULT 0,"
        "  UNIQUE(event_id, occurrence_date)"
        ")"
    )) {
        qWarning() << "Failed to create event_executions table:" << query.lastError().text();
    }

    // Reschedule (MVP3) - помечает, что конкретное вхождение повторяющегося
    // шаблона event_id на дату excluded_date было перенесено и больше не
    // должно генерироваться из правила повторения (см. rescheduleOccurrence()
    // ниже). Без FK - та же причина, что и у categories/event_executions.
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS recurrence_exceptions ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  event_id INTEGER NOT NULL,"
        "  excluded_date TEXT NOT NULL,"
        "  UNIQUE(event_id, excluded_date)"
        ")"
    )) {
        qWarning() << "Failed to create recurrence_exceptions table:" << query.lastError().text();
    }

    // Миграция для баз, созданных в более ранних этапах: собираем список
    // уже существующих колонок и добавляем те, которых не хватает.
    // Для новой (только что созданной) базы этот цикл ничего не делает -
    // все колонки уже есть из CREATE TABLE выше.
    query.exec("PRAGMA table_info(events)");
    QSet<QString> existingColumns;
    while (query.next())
        existingColumns.insert(query.value("name").toString());

    struct ColumnMigration { QString name; QString alterSql; };
    const QVector<ColumnMigration> migrations = {
        {"pomodoros_completed", "ALTER TABLE events ADD COLUMN pomodoros_completed INTEGER NOT NULL DEFAULT 0"},
        {"recurrence_type", "ALTER TABLE events ADD COLUMN recurrence_type TEXT NOT NULL DEFAULT 'none'"},
        {"recurrence_interval", "ALTER TABLE events ADD COLUMN recurrence_interval INTEGER NOT NULL DEFAULT 1"},
        {"recurrence_end_date", "ALTER TABLE events ADD COLUMN recurrence_end_date TEXT"},
        {"priority", "ALTER TABLE events ADD COLUMN priority INTEGER NOT NULL DEFAULT 0"},
        {"timezone", "ALTER TABLE events ADD COLUMN timezone TEXT NOT NULL DEFAULT ''"},
        {"category_id", "ALTER TABLE events ADD COLUMN category_id INTEGER"},
    };

    for (const ColumnMigration &migration : migrations) {
        if (!existingColumns.contains(migration.name)) {
            if (!query.exec(migration.alterSql))
                qWarning() << "Migration failed for column" << migration.name << ":" << query.lastError().text();
        }
    }

    // Stage D3b: счётчик Pomodoro по вхождению доступен, только если столбец
    // реально есть. Для базы, созданной до D3b, его пока нет (его добавит
    // миграция следующего шага) - тогда остаёмся на старом счётчике и
    // новый API в базу не пишет. Если проверить не удалось - считаем, что
    // столбца нет (безопасный вариант).
    m_perOccurrencePomodoro = false;
    if (query.exec("PRAGMA table_info(event_executions)")) {
        while (query.next()) {
            if (query.value("name").toString() == QLatin1String("pomodoros_completed"))
                m_perOccurrencePomodoro = true;
        }
    }
}

EventManager::~EventManager()
{
    // Закрываем соединение и убираем его из реестра Qt SQL явно,
    // иначе при завершении приложения Qt выводит предупреждение
    // "connection still in use" в консоль.
    QSqlDatabase::database(m_connectionName).close();
    QSqlDatabase::removeDatabase(m_connectionName);
}

int EventManager::addEvent(const Event &event)
{
    const auto validation = validateEvent(event);
    if (validation != EventValidationError::None) {
        qWarning() << "addEvent rejected: invalid event" << static_cast<int>(validation);
        return -1;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "INSERT INTO events (title, date, start_time, end_time, description, "
        "recurrence_type, recurrence_interval, recurrence_end_date, priority, timezone, category_id) "
        "VALUES (:title, :date, :start_time, :end_time, :description, "
        ":recurrence_type, :recurrence_interval, :recurrence_end_date, :priority, :timezone, :category_id)"
    );
    query.bindValue(":title", event.title);
    query.bindValue(":date", event.date.toString(Qt::ISODate));
    query.bindValue(":start_time", event.startTime.toString(Qt::ISODate));
    query.bindValue(":end_time", event.endTime.toString(Qt::ISODate));
    query.bindValue(":description", event.description);
    query.bindValue(":recurrence_type", recurrenceTypeToString(event.recurrenceType));
    query.bindValue(":recurrence_interval", event.recurrenceInterval);
    query.bindValue(":recurrence_end_date",
        event.recurrenceEndDate.isValid() ? QVariant(event.recurrenceEndDate.toString(Qt::ISODate)) : QVariant());
    query.bindValue(":priority", event.priority);
    query.bindValue(":timezone", nonNullTimezone(event.timezone));
    query.bindValue(":category_id", event.categoryId >= 0 ? QVariant(event.categoryId) : QVariant());

    if (!query.exec()) {
        qWarning() << "Failed to insert event:" << query.lastError().text();
        return -1;
    }

    return query.lastInsertId().toInt();
}

QVector<QDate> EventManager::executionConflictsForEdit(const Event &edited) const
{
    QVector<QDate> conflicts;

    Event stored;
    if (!eventById(edited.id, stored))
        return conflicts; // события нет - рассогласовывать нечего

    // Даты с "историей": сохранённый статус Running или Completed.
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "SELECT occurrence_date FROM event_executions "
        "WHERE event_id = :id AND status IN (:running, :completed) "
        "ORDER BY occurrence_date"
    );
    query.bindValue(":id", edited.id);
    query.bindValue(":running", executionStatusToString(ExecutionStatus::Running));
    query.bindValue(":completed", executionStatusToString(ExecutionStatus::Completed));
    if (!query.exec()) {
        qWarning() << "Failed to read executions for edit check:" << query.lastError().text();
        return conflicts;
    }

    while (query.next()) {
        const QDate historyDate = QDate::fromString(query.value(0).toString(), Qt::ISODate);
        if (!historyDate.isValid())
            continue;

        if (stored.recurrenceType == RecurrenceType::None) {
            // Одноразовое: значима только запись на его собственной дате.
            if (historyDate != stored.date)
                continue; // старая сирота - не блокируем из-за неё
            const bool movedOrRetimed = edited.date != stored.date || edited.startTime != stored.startTime;
            if (movedOrRetimed || !eventOccursOnDate(edited, historyDate))
                conflicts.append(historyDate);
        } else {
            // Серия: только даты, которые СЕЙЧАС вхождения и перестанут ими быть.
            if (!eventOccursOnDate(stored, historyDate))
                continue; // старая сирота
            if (!eventOccursOnDate(edited, historyDate))
                conflicts.append(historyDate);
        }
    }

    return conflicts;
}

bool EventManager::updateEvent(const Event &event)
{
    const auto validation = validateEvent(event);
    if (validation != EventValidationError::None) {
        qWarning() << "updateEvent rejected: invalid event" << static_cast<int>(validation);
        return false;
    }

    // Stage D1: защита истории выполнения - на уровне модели, чтобы её
    // нельзя было обойти ни диалогом редактирования, ни drag-and-drop,
    // ни любым будущим вызывающим кодом.
    const QVector<QDate> conflicts = executionConflictsForEdit(event);
    if (!conflicts.isEmpty()) {
        qWarning() << "updateEvent rejected: edit would orphan execution history on" << conflicts.first()
                   << "(and" << (conflicts.size() - 1) << "more)";
        return false;
    }

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "UPDATE events SET title = :title, date = :date, start_time = :start_time, "
        "end_time = :end_time, description = :description, "
        "recurrence_type = :recurrence_type, recurrence_interval = :recurrence_interval, "
        "recurrence_end_date = :recurrence_end_date, priority = :priority, timezone = :timezone, "
        "category_id = :category_id "
        "WHERE id = :id"
    );
    query.bindValue(":title", event.title);
    query.bindValue(":date", event.date.toString(Qt::ISODate));
    query.bindValue(":start_time", event.startTime.toString(Qt::ISODate));
    query.bindValue(":end_time", event.endTime.toString(Qt::ISODate));
    query.bindValue(":description", event.description);
    query.bindValue(":recurrence_type", recurrenceTypeToString(event.recurrenceType));
    query.bindValue(":recurrence_interval", event.recurrenceInterval);
    query.bindValue(":recurrence_end_date",
        event.recurrenceEndDate.isValid() ? QVariant(event.recurrenceEndDate.toString(Qt::ISODate)) : QVariant());
    query.bindValue(":priority", event.priority);
    query.bindValue(":timezone", nonNullTimezone(event.timezone));
    query.bindValue(":category_id", event.categoryId >= 0 ? QVariant(event.categoryId) : QVariant());
    query.bindValue(":id", event.id);

    if (!query.exec()) {
        qWarning() << "Failed to update event:" << query.lastError().text();
        return false;
    }

    return query.numRowsAffected() > 0;
}

bool EventManager::removeEvent(int id)
{
    // Stage D4: три удаления - одной транзакцией. Раньше при сбое одного из
    // шагов остальные всё равно выполнялись (в лог шло только предупреждение),
    // и можно было получить, например, удалённое событие с живыми
    // execution-записями. Теперь при любой ошибке - откат и false.
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    if (!db.transaction()) {
        qWarning() << "Failed to start transaction for removeEvent:" << db.lastError().text();
        return false;
    }

    QSqlQuery query(db);

    // Сначала убираем execution-записи этого события (MVP3.0) - иначе
    // они останутся сиротами в event_executions после удаления события
    // (тот же принцип, что и очистка category_id в removeCategory()).
    query.prepare("DELETE FROM event_executions WHERE event_id = :id");
    query.bindValue(":id", id);
    if (!query.exec()) {
        qWarning() << "Failed to clear executions before delete:" << query.lastError().text();
        db.rollback();
        return false;
    }

    // Если удаляемое событие было recurring-шаблоном - его исключения
    // (Reschedule, MVP3) теряют смысл без самого шаблона, иначе остались
    // бы сиротами в recurrence_exceptions (тот же принцип, что и выше).
    query.prepare("DELETE FROM recurrence_exceptions WHERE event_id = :id");
    query.bindValue(":id", id);
    if (!query.exec()) {
        qWarning() << "Failed to clear recurrence exceptions before delete:" << query.lastError().text();
        db.rollback();
        return false;
    }

    query.prepare("DELETE FROM events WHERE id = :id");
    query.bindValue(":id", id);
    if (!query.exec()) {
        qWarning() << "Failed to delete event:" << query.lastError().text();
        db.rollback();
        return false;
    }

    // numRowsAffected() читаем ДО commit(). Если события с таким id не было,
    // поведение прежнее: false (а возможные осиротевшие дочерние строки
    // при этом всё равно очищены - как и раньше).
    const bool removed = query.numRowsAffected() > 0;

    if (!db.commit()) {
        qWarning() << "Failed to commit removeEvent:" << db.lastError().text();
        db.rollback();
        return false;
    }

    return removed;
}

bool EventManager::eventById(int id, Event &outEvent) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(eventsSelectWithCategoryJoin() + " WHERE events.id = :id");
    query.bindValue(":id", id);

    if (!query.exec() || !query.next())
        return false;

    outEvent = eventFromQuery(query);
    return true;
}

bool EventManager::incrementPomodoroCount(int id)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("UPDATE events SET pomodoros_completed = pomodoros_completed + 1 WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        qWarning() << "Failed to increment pomodoro count:" << query.lastError().text();
        return false;
    }

    return query.numRowsAffected() > 0;
}

QVector<Event> EventManager::eventsForDate(const QDate &date) const
{
    QVector<Event> result;

    // 1. Обычные (неповторяющиеся) события, у которых date совпадает буквально.
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(eventsSelectWithCategoryJoin() + " WHERE events.date = :date AND events.recurrence_type = 'none'");
    query.bindValue(":date", date.toString(Qt::ISODate));

    if (!query.exec()) {
        qWarning() << "Failed to load events:" << query.lastError().text();
        return result;
    }

    while (query.next())
        result.append(eventFromQuery(query));

    // 2. Повторяющиеся события - проверяем каждый шаблон через eventOccursOnDate.
    // Шаблонов обычно немного, поэтому не грузим их каждый по отдельному запросу.
    for (const Event &templateEvent : allRecurringTemplates()) {
        if (eventOccursOnDate(templateEvent, date) && !hasRecurrenceException(templateEvent.id, date)) {
            Event occurrence = templateEvent;
            occurrence.date = date; // для отображения показываем именно запрошенную дату
            result.append(occurrence);
        }
    }

    std::sort(result.begin(), result.end(), [](const Event &a, const Event &b) {
        return a.startTime < b.startTime;
    });

    return result;
}

QSet<QDate> EventManager::datesWithEvents(const QDate &rangeStart, const QDate &rangeEnd) const
{
    QSet<QDate> dates;

    if (!rangeStart.isValid() || !rangeEnd.isValid() || rangeStart > rangeEnd)
        return dates;

    // 1. Обычные события внутри диапазона - один SQL-запрос.
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "SELECT DISTINCT date FROM events "
        "WHERE recurrence_type = 'none' AND date BETWEEN :start AND :end"
    );
    query.bindValue(":start", rangeStart.toString(Qt::ISODate));
    query.bindValue(":end", rangeEnd.toString(Qt::ISODate));

    if (!query.exec()) {
        qWarning() << "Failed to load event dates:" << query.lastError().text();
        return dates;
    }

    while (query.next())
        dates.insert(QDate::fromString(query.value(0).toString(), Qt::ISODate));

    // 2. Повторяющиеся события - т.к. диапазон (обычно ~6 недель для сетки
    // календаря) невелик, просто перебираем каждый день диапазона против
    // каждого шаблона. Именно ограниченность диапазона и позволяет не
    // перечислять "все даты навсегда" для событий без даты окончания.
    const QVector<Event> templates = allRecurringTemplates();
    for (QDate day = rangeStart; day <= rangeEnd; day = day.addDays(1)) {
        for (const Event &templateEvent : templates) {
            // Этап C - вхождение, перенесённое на другую дату, не должно
            // продолжать отмечать старый день (то же условие, что в
            // eventsForDate()/eventsInRange()). Если у ЭТОГО шаблона на этот
            // день есть исключение - просто переходим к следующему шаблону.
            if (eventOccursOnDate(templateEvent, day) && !hasRecurrenceException(templateEvent.id, day)) {
                dates.insert(day);
                break; // на этот день уже есть хотя бы одно событие, дальше не проверяем
            }
        }
    }

    return dates;
}

QVector<Event> EventManager::eventsInRange(const QDate &rangeStart, const QDate &rangeEnd) const
{
    QVector<Event> result;

    if (!rangeStart.isValid() || !rangeEnd.isValid() || rangeStart > rangeEnd)
        return result;

    // 1. Обычные события внутри диапазона - один SQL-запрос.
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        eventsSelectWithCategoryJoin() + " WHERE events.recurrence_type = 'none' AND events.date BETWEEN :start AND :end"
    );
    query.bindValue(":start", rangeStart.toString(Qt::ISODate));
    query.bindValue(":end", rangeEnd.toString(Qt::ISODate));

    if (!query.exec()) {
        qWarning() << "Failed to load events in range:" << query.lastError().text();
        return result;
    }

    while (query.next())
        result.append(eventFromQuery(query));

    // 2. Повторяющиеся события - та же идея, что в datesWithEvents(): диапазон
    // (обычно ~6 недель для сетки месяца) невелик, поэтому просто перебираем
    // каждый день против каждого шаблона.
    const QVector<Event> templates = allRecurringTemplates();
    for (QDate day = rangeStart; day <= rangeEnd; day = day.addDays(1)) {
        for (const Event &templateEvent : templates) {
            if (eventOccursOnDate(templateEvent, day) && !hasRecurrenceException(templateEvent.id, day)) {
                Event occurrence = templateEvent;
                occurrence.date = day;
                result.append(occurrence);
            }
        }
    }

    std::sort(result.begin(), result.end(), [](const Event &a, const Event &b) {
        if (a.date != b.date)
            return a.date < b.date;
        return a.startTime < b.startTime;
    });

    return result;
}

QVector<Event> EventManager::allRecurringTemplates() const
{
    QVector<Event> templates;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(eventsSelectWithCategoryJoin() + " WHERE events.recurrence_type <> 'none'")) {
        qWarning() << "Failed to load recurring events:" << query.lastError().text();
        return templates;
    }

    while (query.next())
        templates.append(eventFromQuery(query));

    return templates;
}

int EventManager::addCategory(const Category &category)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("INSERT INTO categories (name, color) VALUES (:name, :color)");
    query.bindValue(":name", category.name);
    query.bindValue(":color", category.color);

    if (!query.exec()) {
        qWarning() << "Failed to insert category:" << query.lastError().text();
        return -1;
    }

    return query.lastInsertId().toInt();
}

bool EventManager::updateCategory(const Category &category)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("UPDATE categories SET name = :name, color = :color WHERE id = :id");
    query.bindValue(":name", category.name);
    query.bindValue(":color", category.color);
    query.bindValue(":id", category.id);

    if (!query.exec()) {
        qWarning() << "Failed to update category:" << query.lastError().text();
        return false;
    }

    return query.numRowsAffected() > 0;
}

bool EventManager::removeCategory(int id)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));

    // Сначала "отвязываем" от категории все события, которые на неё
    // ссылались - без этого шага у них остался бы category_id, ведущий
    // в никуда (строка в categories уже удалена). Раз в этой схеме нет
    // настоящих FK-констрейнтов, целостность поддерживаем вручную, здесь.
    query.prepare("UPDATE events SET category_id = NULL WHERE category_id = :id");
    query.bindValue(":id", id);
    if (!query.exec())
        qWarning() << "Failed to clear category_id before delete:" << query.lastError().text();

    query.prepare("DELETE FROM categories WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        qWarning() << "Failed to delete category:" << query.lastError().text();
        return false;
    }

    return query.numRowsAffected() > 0;
}

bool EventManager::categoryById(int id, Category &outCategory) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT * FROM categories WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec() || !query.next())
        return false;

    outCategory.id = query.value("id").toInt();
    outCategory.name = query.value("name").toString();
    outCategory.color = query.value("color").toString();
    return true;
}

QVector<Category> EventManager::allCategories() const
{
    QVector<Category> result;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec("SELECT * FROM categories ORDER BY name COLLATE NOCASE")) {
        qWarning() << "Failed to load categories:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        Category category;
        category.id = query.value("id").toInt();
        category.name = query.value("name").toString();
        category.color = query.value("color").toString();
        result.append(category);
    }

    return result;
}

bool EventManager::executionForOccurrence(int eventId, const QDate &occurrenceDate, EventExecution &outExecution) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT * FROM event_executions WHERE event_id = :event_id AND occurrence_date = :occurrence_date");
    query.bindValue(":event_id", eventId);
    query.bindValue(":occurrence_date", occurrenceDate.toString(Qt::ISODate));

    if (!query.exec() || !query.next())
        return false;

    outExecution.id = query.value("id").toInt();
    outExecution.eventId = query.value("event_id").toInt();
    outExecution.occurrenceDate = QDate::fromString(query.value("occurrence_date").toString(), Qt::ISODate);
    outExecution.status = executionStatusFromString(query.value("status").toString());

    const QString actualStartStr = query.value("actual_start").toString();
    outExecution.actualStart = actualStartStr.isEmpty()
        ? QDateTime() : QDateTime::fromString(actualStartStr, Qt::ISODate);

    const QString actualEndStr = query.value("actual_end").toString();
    outExecution.actualEnd = actualEndStr.isEmpty()
        ? QDateTime() : QDateTime::fromString(actualEndStr, Qt::ISODate);

    // Stage D3b: на базе без столбца поле не читаем вовсе (обращение к
    // несуществующему имени поля печатает предупреждение Qt при каждом вызове).
    outExecution.pomodorosCompleted = m_perOccurrencePomodoro
        ? query.value("pomodoros_completed").toInt()
        : 0;

    return true;
}

bool EventManager::upsertExecution(const EventExecution &execution)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);

    // Stage D3b: UPDATE существующей строки вместо INSERT OR REPLACE.
    // REPLACE удаляет конфликтующую строку и вставляет новую целиком, из-за
    // чего столбцы вне списка INSERT (pomodoros_completed) сбрасывались бы в
    // DEFAULT, а id менялся. UPDATE трогает только три перечисленных поля.
    // Значения actual_start/actual_end записываются как есть (невалидные -
    // как NULL), то есть для этих полей семантика прежняя: запись целиком
    // отражает переданное состояние, а решение, что именно туда класть,
    // принимают startOccurrence()/completeOccurrence().
    QSqlQuery update(db);
    update.prepare(
        "UPDATE event_executions SET status = :status, actual_start = :actual_start, "
        "actual_end = :actual_end "
        "WHERE event_id = :event_id AND occurrence_date = :occurrence_date"
    );
    update.bindValue(":status", executionStatusToString(execution.status));
    update.bindValue(":actual_start",
        execution.actualStart.isValid() ? QVariant(execution.actualStart.toString(Qt::ISODate)) : QVariant());
    update.bindValue(":actual_end",
        execution.actualEnd.isValid() ? QVariant(execution.actualEnd.toString(Qt::ISODate)) : QVariant());
    update.bindValue(":event_id", execution.eventId);
    update.bindValue(":occurrence_date", execution.occurrenceDate.toString(Qt::ISODate));

    if (!update.exec()) {
        qWarning() << "Failed to update execution state:" << update.lastError().text();
        return false;
    }
    if (update.numRowsAffected() > 0)
        return true; // строка была - обновлена на месте, id и счётчик сохранены

    // Строки ещё нет (по вхождению раньше не было действий) - создаём.
    QSqlQuery insert(db);
    insert.prepare(
        "INSERT INTO event_executions "
        "(event_id, occurrence_date, status, actual_start, actual_end) "
        "VALUES (:event_id, :occurrence_date, :status, :actual_start, :actual_end)"
    );
    insert.bindValue(":event_id", execution.eventId);
    insert.bindValue(":occurrence_date", execution.occurrenceDate.toString(Qt::ISODate));
    insert.bindValue(":status", executionStatusToString(execution.status));
    insert.bindValue(":actual_start",
        execution.actualStart.isValid() ? QVariant(execution.actualStart.toString(Qt::ISODate)) : QVariant());
    insert.bindValue(":actual_end",
        execution.actualEnd.isValid() ? QVariant(execution.actualEnd.toString(Qt::ISODate)) : QVariant());

    if (!insert.exec()) {
        qWarning() << "Failed to save execution state:" << insert.lastError().text();
        return false;
    }

    return true;
}

int EventManager::pomodoroCountForOccurrence(int eventId, const QDate &occurrenceDate) const
{
    if (!m_perOccurrencePomodoro)
        return 0;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "SELECT pomodoros_completed FROM event_executions "
        "WHERE event_id = :event_id AND occurrence_date = :occurrence_date"
    );
    query.bindValue(":event_id", eventId);
    query.bindValue(":occurrence_date", occurrenceDate.toString(Qt::ISODate));

    if (!query.exec() || !query.next())
        return 0;

    return query.value(0).toInt();
}

bool EventManager::incrementPomodoroCountForOccurrence(int eventId, const QDate &occurrenceDate)
{
    // Пока столбца нет в базе, новый API ничего не пишет (см. объявление).
    if (!m_perOccurrencePomodoro || !occurrenceDate.isValid())
        return false;

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    if (!db.transaction()) {
        qWarning() << "Failed to start transaction for pomodoro count:" << db.lastError().text();
        return false;
    }

    // Событие должно существовать - иначе (например, его удалили при
    // работающем таймере) INSERT ниже создал бы осиротевшую запись.
    QSqlQuery exists(db);
    exists.prepare("SELECT 1 FROM events WHERE id = :id");
    exists.bindValue(":id", eventId);
    if (!exists.exec() || !exists.next()) {
        db.rollback();
        return false;
    }

    const QString dateText = occurrenceDate.toString(Qt::ISODate);

    QSqlQuery update(db);
    update.prepare(
        "UPDATE event_executions SET pomodoros_completed = pomodoros_completed + 1 "
        "WHERE event_id = :event_id AND occurrence_date = :occurrence_date"
    );
    update.bindValue(":event_id", eventId);
    update.bindValue(":occurrence_date", dateText);
    if (!update.exec()) {
        qWarning() << "Failed to increment occurrence pomodoro count:" << update.lastError().text();
        db.rollback();
        return false;
    }

    if (update.numRowsAffected() == 0) {
        // Записи по вхождению ещё нет - создаём Planned-запись со счётчиком 1.
        QSqlQuery insert(db);
        insert.prepare(
            "INSERT INTO event_executions (event_id, occurrence_date, status, pomodoros_completed) "
            "VALUES (:event_id, :occurrence_date, :status, 1)"
        );
        insert.bindValue(":event_id", eventId);
        insert.bindValue(":occurrence_date", dateText);
        insert.bindValue(":status", executionStatusToString(ExecutionStatus::Planned));
        if (!insert.exec()) {
            qWarning() << "Failed to create occurrence pomodoro record:" << insert.lastError().text();
            db.rollback();
            return false;
        }
    }

    if (!db.commit()) {
        qWarning() << "Failed to commit pomodoro count:" << db.lastError().text();
        db.rollback();
        return false;
    }

    return true;
}

bool EventManager::startOccurrence(int eventId, const QDate &occurrenceDate, const QDateTime &startedAt)
{
    // Stage D1: правило перехода живёт здесь, а не только в состоянии кнопок
    // UI. Проверяем по СОХРАНЁННОМУ статусу: вычисляемые Planned/Missed без
    // записи в БД разрешены одинаково, так что "сейчас" для проверки не нужно.
    EventExecution existing;
    if (executionForOccurrence(eventId, occurrenceDate, existing)) {
        if (existing.status != ExecutionStatus::Planned && existing.status != ExecutionStatus::Missed) {
            qWarning() << "startOccurrence rejected: occurrence is already"
                       << executionStatusToString(existing.status);
            return false; // запись (actualStart/actualEnd) не трогаем
        }
    }

    EventExecution execution;
    execution.eventId = eventId;
    execution.occurrenceDate = occurrenceDate;
    execution.status = ExecutionStatus::Running;
    execution.actualStart = startedAt;
    // actualEnd остаётся невалидным - вхождение ещё не завершено.
    return upsertExecution(execution);
}

bool EventManager::completeOccurrence(int eventId, const QDate &occurrenceDate, const QDateTime &completedAt)
{
    EventExecution existing;
    const bool hasExisting = executionForOccurrence(eventId, occurrenceDate, existing);

    // Stage D1: Complete допустим только из Planned/Running/Missed (или без
    // записи). Повторный Complete не должен сдвигать actualEnd, а из
    // Postponed/Cancelled завершать нельзя.
    if (hasExisting
        && existing.status != ExecutionStatus::Planned
        && existing.status != ExecutionStatus::Running
        && existing.status != ExecutionStatus::Missed) {
        qWarning() << "completeOccurrence rejected: occurrence is already"
                   << executionStatusToString(existing.status);
        return false; // запись не трогаем
    }

    EventExecution execution;
    execution.eventId = eventId;
    execution.occurrenceDate = occurrenceDate;
    execution.status = ExecutionStatus::Completed;

    if (hasExisting && existing.actualStart.isValid()) {
        // Было startOccurrence() до этого - "Track actual time" (раздел 4):
        // actualStart уже зафиксирован, теперь фиксируем и actualEnd.
        execution.actualStart = existing.actualStart;
        execution.actualEnd = completedAt;
    }
    // Иначе - "Manual completion" (раздел 4): Complete нажали без
    // предварительного Start, actualStart/actualEnd остаются невалидными.

    return upsertExecution(execution);
}

ExecutionStatus EventManager::effectiveStatus(int eventId, const QDate &occurrenceDate,
                                               const QTime &plannedStart, const QTime &plannedEnd,
                                               const QDateTime &now, int gracePeriodMinutes) const
{
    EventExecution execution;
    const bool hasExecution = executionForOccurrence(eventId, occurrenceDate, execution);
    return resolveExecutionStatus(
        occurrenceDate, plannedStart, plannedEnd,
        hasExecution ? &execution : nullptr,
        now, gracePeriodMinutes
    );
}

NowSnapshot EventManager::nowSnapshot(const QDate &date, const QDateTime &now, int gracePeriodMinutes) const
{
    NowSnapshot snapshot;

    const QVector<Event> events = eventsForDate(date);
    snapshot.allForDate.reserve(events.size());
    for (const Event &event : events) {
        EventExecution execution;
        const bool hasExecution = executionForOccurrence(event.id, event.date, execution);

        EventWithStatus item;
        item.event = event;
        item.execution = hasExecution ? execution : EventExecution();
        item.status = resolveExecutionStatus(
            event.date, event.startTime, event.endTime,
            hasExecution ? &execution : nullptr, now, gracePeriodMinutes
        );

        if (item.status == ExecutionStatus::Missed)
            ++snapshot.missedCount;

        snapshot.allForDate.append(item);
    }

    const QTime nowTime = now.time();

    EventWithStatus current;
    if (findCurrentTask(snapshot.allForDate, nowTime, current)) {
        snapshot.hasCurrent = true;
        snapshot.current = current;
    }

    EventWithStatus next;
    if (findNextTask(snapshot.allForDate, nowTime, snapshot.hasCurrent ? &snapshot.current : nullptr, next)) {
        snapshot.hasNext = true;
        snapshot.next = next;
    }

    return snapshot;
}

bool EventManager::hasRecurrenceException(int eventId, const QDate &date) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "SELECT 1 FROM recurrence_exceptions WHERE event_id = :event_id AND excluded_date = :excluded_date"
    );
    query.bindValue(":event_id", eventId);
    query.bindValue(":excluded_date", date.toString(Qt::ISODate));

    if (!query.exec()) {
        qWarning() << "Failed to check recurrence exception:" << query.lastError().text();
        return false; // безопасный дефолт - считаем, что не исключено
    }

    return query.next();
}

bool EventManager::rescheduleOccurrence(int eventId, const QDate &occurrenceDate,
                                         const QDate &newDate, const QTime &newStart, const QTime &newEnd,
                                         int *outNewEventId, const QDateTime &now)
{
    if (!newDate.isValid() || !newStart.isValid() || !newEnd.isValid() || newStart >= newEnd)
        return false;

    Event event;
    if (!eventById(eventId, event))
        return false;

    if (event.recurrenceType == RecurrenceType::None) {
        // Ветка A: разовое событие - вхождение и событие это одна и та же
        // строка, переносится прямо через updateEvent(). Никакой exception,
        // никакого нового event_id, Execution не трогается вообще (см.
        // план - у Planned/Missed execution-записи и так нет).
        if (occurrenceDate != event.date)
            return false; // occurrenceDate обязан соответствовать единственной дате разового события

        const ExecutionStatus status = effectiveStatus(
            event.id, event.date, event.startTime, event.endTime, now);
        if (status != ExecutionStatus::Planned && status != ExecutionStatus::Missed)
            return false;

        event.date = newDate;
        event.startTime = newStart;
        event.endTime = newEnd;
        return updateEvent(event);
    }

    // Ветка B: event - строка ШАБЛОНА серии (event.date здесь - дата якоря,
    // НЕ occurrenceDate), occurrenceDate - какое конкретно вхождение
    // переносится. Шаблон ниже не меняется ни единым UPDATE.
    if (!eventOccursOnDate(event, occurrenceDate))
        return false; // occurrenceDate - не настоящее вхождение этого шаблона

    if (hasRecurrenceException(event.id, occurrenceDate))
        return false; // это вхождение уже было перенесено раньше

    const ExecutionStatus status = effectiveStatus(
        event.id, occurrenceDate, event.startTime, event.endTime, now);
    if (status != ExecutionStatus::Planned && status != ExecutionStatus::Missed)
        return false;

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    if (!db.transaction()) {
        qWarning() << "Failed to start reschedule transaction:" << db.lastError().text();
        return false;
    }

    QSqlQuery exceptionQuery(db);
    exceptionQuery.prepare(
        "INSERT INTO recurrence_exceptions (event_id, excluded_date) VALUES (:event_id, :excluded_date)"
    );
    exceptionQuery.bindValue(":event_id", event.id);
    exceptionQuery.bindValue(":excluded_date", occurrenceDate.toString(Qt::ISODate));
    if (!exceptionQuery.exec()) {
        qWarning() << "Failed to insert recurrence exception:" << exceptionQuery.lastError().text();
        db.rollback();
        return false;
    }

    Event newEvent;
    newEvent.title = event.title;
    newEvent.description = event.description;
    newEvent.date = newDate;
    newEvent.startTime = newStart;
    newEvent.endTime = newEnd;
    newEvent.recurrenceType = RecurrenceType::None;
    newEvent.priority = event.priority;
    newEvent.timezone = event.timezone;
    newEvent.categoryId = event.categoryId;
    newEvent.pomodorosCompleted = 0; // новое независимое событие - не копия истории серии

    // addEvent() использует QSqlDatabase::database(m_connectionName) - то же
    // именованное соединение, на котором уже открыта транзакция выше, так
    // что её INSERT автоматически оказывается частью этой же транзакции,
    // без единой правки внутри addEvent().
    const int newEventId = addEvent(newEvent);
    if (newEventId <= 0) {
        db.rollback();
        return false;
    }

    if (!db.commit()) {
        qWarning() << "Failed to commit reschedule transaction:" << db.lastError().text();
        db.rollback();
        return false;
    }

    if (outNewEventId)
        *outNewEventId = newEventId;

    return true;
}
