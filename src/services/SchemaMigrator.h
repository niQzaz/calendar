#pragma once

#include <QString>
#include <QVector>
#include <functional>

class QSqlDatabase;

// Trusted application-owned steps, ordered 1..N. Callbacks must not
// commit/rollback, change user_version, or perform external side effects.
struct SchemaMigration
{
    int version;
    std::function<bool(QSqlDatabase &, QString &)> apply;
};

struct MigrationResult
{
    bool ok = false;
    int fromVersion = -1;
    int toVersion = -1;
    QString error;
};

// Caller owns an open QSQLITE connection on the current thread, with no
// active transaction or concurrent writers. Back up closed file DBs first.
// All pending steps and user_version updates are one transaction.
MigrationResult migrateSchema(QSqlDatabase &db, const QVector<SchemaMigration> &steps);

// Version 1 describes the existing normalized schema, including the
// supported legacy execution table without the occurrence Pomodoro column.
// Explicit invocation only; not yet called by production startup.
QVector<SchemaMigration> baselineSchemaMigrations();
