#include "SchemaMigrator.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSet>
#include <QStringList>
#include <QVariant>

namespace {
bool readVersion(QSqlDatabase &db, int &version, QString &error)
{
    QSqlQuery query(db);
    if (!query.exec("PRAGMA user_version") || !query.next()) {
        error = QStringLiteral("Cannot read user_version: ") + query.lastError().text();
        return false;
    }
    bool ok = false;
    version = query.value(0).toInt(&ok);
    if (!ok)
        error = QStringLiteral("Invalid user_version");
    return ok;
}

bool integrityOk(QSqlDatabase &db, QString &error)
{
    QSqlQuery query(db);
    if (!query.exec("PRAGMA integrity_check") || !query.next()) {
        error = QStringLiteral("Cannot check database integrity: ") + query.lastError().text();
        return false;
    }
    if (query.value(0).toString() != QStringLiteral("ok") || query.next()
        || query.lastError().isValid()) {
        error = QStringLiteral("Database integrity check failed");
        return false;
    }
    return true;
}

bool checkColumns(QSqlDatabase &db, const QString &table,
                  const QStringList &required, QString &error)
{
    // Table names are fixed internal constants, not user input.
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table))) {
        error = query.lastError().text();
        return false;
    }
    QSet<QString> found;
    while (query.next())
        found.insert(query.value("name").toString());
    if (query.lastError().isValid()) {
        error = query.lastError().text();
        return false;
    }
    for (const auto &column : required) {
        if (!found.contains(column)) {
            error = QStringLiteral("Missing baseline column %1.%2").arg(table, column);
            return false;
        }
    }
    return true;
}

bool checkBaseline(QSqlDatabase &db, QString &error)
{
    return checkColumns(db, "events",
        {"id", "title", "date", "start_time", "end_time", "description",
         "pomodoros_completed", "recurrence_type", "recurrence_interval",
         "recurrence_end_date", "priority", "timezone", "category_id"}, error)
        && checkColumns(db, "categories", {"id", "name", "color"}, error)
        && checkColumns(db, "event_executions",
            {"id", "event_id", "occurrence_date", "status", "actual_start", "actual_end"}, error)
        && checkColumns(db, "recurrence_exceptions",
            {"id", "event_id", "excluded_date"}, error);
}
}

MigrationResult migrateSchema(QSqlDatabase &db, const QVector<SchemaMigration> &steps)
{
    MigrationResult result;
    if (!db.isOpen() || db.driverName() != QStringLiteral("QSQLITE")) {
        result.error = QStringLiteral("An open QSQLITE connection is required");
        return result;
    }
    for (qsizetype i = 0; i < steps.size(); ++i) {
        if (steps[i].version != i + 1 || !steps[i].apply) {
            result.error = QStringLiteral("Migration registry must be contiguous from version 1");
            return result;
        }
    }

    if (!db.transaction()) {
        result.error = db.lastError().text();
        return result;
    }
    const auto fail = [&](QString error) {
        if (!db.rollback())
            error += QStringLiteral("; rollback failed: ") + db.lastError().text();
        result.error = error;
        return result;
    };

    QString error;
    if (!readVersion(db, result.fromVersion, error))
        return fail(error);
    result.toVersion = result.fromVersion;
    if (result.fromVersion < 0 || result.fromVersion > steps.size())
        return fail(QStringLiteral("Unsupported schema version %1").arg(result.fromVersion));
    if (!integrityOk(db, error))
        return fail(error);

    for (int i = result.fromVersion; i < steps.size(); ++i) {
        error.clear();
        if (!steps[i].apply(db, error))
            return fail(QStringLiteral("Migration %1 failed: %2").arg(steps[i].version).arg(error));
        {
            QSqlQuery query(db);
            if (!query.exec(QStringLiteral("PRAGMA user_version = %1").arg(steps[i].version)))
                error = query.lastError().text();
        }
        if (!error.isEmpty())
            return fail(error);
    }
    if (!integrityOk(db, error))
        return fail(error);
    int actual = -1;
    if (!readVersion(db, actual, error))
        return fail(error);
    if (actual != steps.size())
        return fail(QStringLiteral("Unexpected final schema version"));
    if (!db.commit())
        return fail(QStringLiteral("Commit failed: ") + db.lastError().text());

    result.ok = true;
    result.toVersion = actual;
    return result;
}

QVector<SchemaMigration> baselineSchemaMigrations()
{
    return {{1, checkBaseline}};
}
