#include <QtTest>
#include <QFile>
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include "services/EventManager.h"
#include "services/SchemaMigrator.h"

namespace {
// All connections in this suite refer to synthetic temporary files or memory.
class Connection
{
public:
    Connection(const QString &path, const QString &name)
        : db(QSqlDatabase::addDatabase("QSQLITE", name)), m_name(name)
    {
        db.setDatabaseName(path);
    }
    ~Connection()
    {
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_name);
    }
    QSqlDatabase db;
private:
    QString m_name;
};

bool sql(QSqlDatabase &db, const QString &statement)
{
    QSqlQuery query(db);
    return query.exec(statement);
}

QVariant scalar(QSqlDatabase &db, const QString &statement)
{
    QSqlQuery query(db);
    if (!query.exec(statement) || !query.next())
        return {};
    return query.value(0);
}

bool hasColumn(QSqlDatabase &db, const QString &table, const QString &name)
{
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table)))
        return false;
    while (query.next())
        if (query.value("name").toString() == name)
            return true;
    return false;
}

bool makeLegacy(QSqlDatabase &db)
{
    return sql(db, "CREATE TABLE events (id INTEGER PRIMARY KEY AUTOINCREMENT, title TEXT NOT NULL, "
                   "date TEXT NOT NULL, start_time TEXT NOT NULL, end_time TEXT NOT NULL, description TEXT, "
                   "pomodoros_completed INTEGER NOT NULL DEFAULT 0, extra_note TEXT)")
        && sql(db, "INSERT INTO events VALUES (41,'Legacy task','2026-12-14','10:00','11:00','note',7,'keep')")
        && sql(db, "CREATE TABLE event_executions (id INTEGER PRIMARY KEY AUTOINCREMENT, event_id INTEGER NOT NULL, "
                   "occurrence_date TEXT NOT NULL, status TEXT NOT NULL DEFAULT 'planned', "
                   "actual_start TEXT, actual_end TEXT, UNIQUE(event_id, occurrence_date))")
        && sql(db, "INSERT INTO event_executions VALUES (9,41,'2026-12-14','completed',"
                   "'2026-12-14T10:00:00','2026-12-14T10:30:00')")
        && sql(db, "CREATE TABLE categories (id INTEGER PRIMARY KEY AUTOINCREMENT,name TEXT NOT NULL,color TEXT NOT NULL)")
        && sql(db, "INSERT INTO categories VALUES (3,'Study','#123456')")
        && sql(db, "CREATE TABLE recurrence_exceptions (id INTEGER PRIMARY KEY AUTOINCREMENT,event_id INTEGER NOT NULL,"
                   "excluded_date TEXT NOT NULL,UNIQUE(event_id,excluded_date))")
        && sql(db, "INSERT INTO recurrence_exceptions VALUES (4,41,'2026-12-15')");
}
}

class TestSchemaMigrations : public QObject
{
    Q_OBJECT
private slots:
    void currentSchemaAndRepeat();
    void legacyBackupAndRestore();
    void rollbackAllSteps();
    void rejectsUnsupportedVersionAndInvalidRegistry();
    void rejectsIncompleteBaseline();
};

void TestSchemaMigrations::currentSchemaAndRepeat()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath("current.sqlite");
    int id = -1;
    const QDate day(2026,12,14);
    {
        EventManager manager(path, "cal02_migration_current_seed");
        Event event;
        event.title = "Current task";
        event.date = day;
        event.startTime = QTime(10,0);
        event.endTime = QTime(11,0);
        id = manager.addEvent(event);
        QVERIFY(id > 0);
        QVERIFY(manager.startOccurrence(id, day, QDateTime(day,QTime(10,0))));
        QVERIFY(manager.incrementPomodoroCountForOccurrence(id, day));
    }
    {
        Connection c(path, "cal02_migration_current");
        QVERIFY(c.db.open());
        auto result = migrateSchema(c.db, baselineSchemaMigrations());
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.fromVersion, 0);
        QCOMPARE(result.toVersion, 1);
        QVERIFY(hasColumn(c.db, "event_executions", "pomodoros_completed"));
        QCOMPARE(scalar(c.db, "SELECT pomodoros_completed FROM event_executions").toInt(), 1);
        result = migrateSchema(c.db, baselineSchemaMigrations());
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.fromVersion, 1);
        QCOMPARE(result.toVersion, 1);
    }
    EventManager manager(path, "cal02_migration_current_reopen");
    EventExecution execution;
    QVERIFY(manager.executionForOccurrence(id, day, execution));
    QVERIFY(execution.status == ExecutionStatus::Running);
    QCOMPARE(execution.pomodorosCompleted, 1);
}

void TestSchemaMigrations::legacyBackupAndRestore()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto path = temp.filePath("legacy.sqlite");
    const auto backup = temp.filePath("legacy.backup");
    const auto restored = temp.filePath("restored.sqlite");
    {
        Connection c(path, "cal02_migration_legacy_seed");
        QVERIFY(c.db.open());
        QVERIFY(makeLegacy(c.db));
    }
    // Closed fixture, default rollback journal; never copy a live WAL database.
    QVERIFY(QFile::copy(path, backup));
    {
        EventManager manager(path, "cal02_migration_legacy_normalize");
        QVERIFY(!manager.perOccurrencePomodoroSupported());
        Event event;
        QVERIFY(manager.eventById(41, event));
        QCOMPARE(event.pomodorosCompleted, 7);
    }
    {
        Connection c(path, "cal02_migration_legacy");
        QVERIFY(c.db.open());
        const auto result = migrateSchema(c.db, baselineSchemaMigrations());
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.toVersion, 1);
        QCOMPARE(scalar(c.db, "SELECT extra_note FROM events WHERE id=41").toString(), QString("keep"));
        QCOMPARE(scalar(c.db, "SELECT pomodoros_completed FROM events WHERE id=41").toInt(), 7);
        QCOMPARE(scalar(c.db, "SELECT actual_end FROM event_executions WHERE id=9").toString(),
                 QString("2026-12-14T10:30:00"));
        QCOMPARE(scalar(c.db, "SELECT name FROM categories WHERE id=3").toString(), QString("Study"));
        QCOMPARE(scalar(c.db, "SELECT excluded_date FROM recurrence_exceptions WHERE id=4").toString(), QString("2026-12-15"));
        QVERIFY(!hasColumn(c.db, "event_executions", "pomodoros_completed"));
    }
    QVERIFY(QFile::copy(backup, restored));
    Connection c(restored, "cal02_migration_restored");
    QVERIFY(c.db.open());
    QCOMPARE(scalar(c.db, "PRAGMA user_version").toInt(), 0);
    QCOMPARE(scalar(c.db, "SELECT pomodoros_completed FROM events WHERE id=41").toInt(), 7);
    QCOMPARE(scalar(c.db, "SELECT extra_note FROM events WHERE id=41").toString(), QString("keep"));
    QVERIFY(!hasColumn(c.db, "events", "recurrence_type"));
    QCOMPARE(scalar(c.db, "PRAGMA integrity_check").toString(), QString("ok"));
}

void TestSchemaMigrations::rollbackAllSteps()
{
    Connection c(":memory:", "cal02_migration_rollback");
    QVERIFY(c.db.open());
    QVERIFY(sql(c.db, "CREATE TABLE fixture (value INTEGER)"));
    QVERIFY(sql(c.db, "INSERT INTO fixture VALUES (7)"));
    const QVector<SchemaMigration> steps{
        {1, [](QSqlDatabase &db, QString &error) {
            QSqlQuery query(db);
            if (query.exec("ALTER TABLE fixture ADD COLUMN marker INTEGER DEFAULT 0")
                && query.exec("UPDATE fixture SET value=99"))
                return true;
            error = query.lastError().text();
            return false;
        }},
        {2, [](QSqlDatabase &db, QString &error) {
            QSqlQuery query(db);
            if (query.exec("INSERT INTO nonexistent_table VALUES (1)"))
                return true;
            error = query.lastError().text();
            return false;
        }}
    };
    const auto result = migrateSchema(c.db, steps);
    QVERIFY(!result.ok);
    QVERIFY(result.error.contains("Migration 2 failed"));
    QCOMPARE(scalar(c.db, "PRAGMA user_version").toInt(), 0);
    QCOMPARE(scalar(c.db, "SELECT value FROM fixture").toInt(), 7);
    QVERIFY(!hasColumn(c.db, "fixture", "marker"));
    QCOMPARE(scalar(c.db, "PRAGMA integrity_check").toString(), QString("ok"));
}

void TestSchemaMigrations::rejectsUnsupportedVersionAndInvalidRegistry()
{
    Connection c(":memory:", "cal02_migration_future");
    QVERIFY(c.db.open());
    QVERIFY(sql(c.db, "PRAGMA user_version=99"));
    QVERIFY(!migrateSchema(c.db, baselineSchemaMigrations()).ok);
    QCOMPARE(scalar(c.db, "PRAGMA user_version").toInt(), 99);
    QVERIFY(sql(c.db, "PRAGMA user_version=0"));
    const QVector<SchemaMigration> gap{{2, [](QSqlDatabase &, QString &) { return true; }}};
    QVERIFY(!migrateSchema(c.db, gap).ok);
    QCOMPARE(scalar(c.db, "PRAGMA user_version").toInt(), 0);
}

void TestSchemaMigrations::rejectsIncompleteBaseline()
{
    Connection c(":memory:", "cal02_migration_incomplete");
    QVERIFY(c.db.open());
    const auto result = migrateSchema(c.db, baselineSchemaMigrations());
    QVERIFY(!result.ok);
    QVERIFY(result.error.contains("Missing baseline column"));
    QCOMPARE(scalar(c.db, "PRAGMA user_version").toInt(), 0);
}

QTEST_GUILESS_MAIN(TestSchemaMigrations)
#include "test_schema_migrations.moc"
