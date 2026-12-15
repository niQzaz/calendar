#include <QtTest>
#include "services/CalendarCommands.h"
#include "services/EventManager.h"

namespace {
const QDate day(2026, 12, 14);
const QDateTime at(day, QTime(10, 5));
Event fixture(RecurrenceType recurrence = RecurrenceType::None)
{
    Event event;
    event.title = QStringLiteral("Synthetic task");
    event.date = day;
    event.startTime = QTime(10, 0);
    event.endTime = QTime(11, 0);
    event.recurrenceType = recurrence;
    return event;
}
}

class TestCalendarCommands : public QObject
{
    Q_OBJECT
private slots:
    void nowAndTransitions();
    void rejectsInvalidAndMissing();
    void recurringKeysAndExceptions();
    void manualCompletion();
};

void TestCalendarCommands::nowAndTransitions()
{
    EventManager db(":memory:", "cal02_commands_transitions");
    CalendarCommands commands(db);
    const int id = db.addEvent(fixture());
    QVERIFY(id > 0);
    const OccurrenceKey key{id, day};
    const auto snapshot = commands.now(day, at);
    QVERIFY(snapshot.hasCurrent);
    QCOMPARE(snapshot.current.event.id, id);
    EventExecution stored;
    QVERIFY(!db.executionForOccurrence(id, day, stored));
    QVERIFY(commands.start(key, at) == CommandResult::Success);
    QVERIFY(commands.start(key, at.addSecs(10)) == CommandResult::Rejected);
    QVERIFY(commands.complete(key, at.addSecs(60)) == CommandResult::Success);
    QVERIFY(commands.complete(key, at.addSecs(120)) == CommandResult::Rejected);
    QVERIFY(db.executionForOccurrence(id, day, stored));
    QVERIFY(stored.status == ExecutionStatus::Completed);
    QCOMPARE(stored.actualStart, at);
    QCOMPARE(stored.actualEnd, at.addSecs(60));
}

void TestCalendarCommands::rejectsInvalidAndMissing()
{
    EventManager db(":memory:", "cal02_commands_invalid");
    CalendarCommands commands(db);
    const int id = db.addEvent(fixture());
    QVERIFY(id > 0);
    QVERIFY(commands.start({-1, day}, at) == CommandResult::InvalidOccurrence);
    QVERIFY(commands.complete({id, QDate()}, at) == CommandResult::InvalidOccurrence);
    QVERIFY(commands.start({id, day}, QDateTime()) == CommandResult::InvalidTimestamp);
    QVERIFY(commands.complete({id, day}, QDateTime()) == CommandResult::InvalidTimestamp);
    QVERIFY(commands.start({id + 100, day}, at) == CommandResult::OccurrenceUnavailable);
    QVERIFY(commands.complete({id, day.addDays(1)}, at) == CommandResult::OccurrenceUnavailable);
    EventExecution stored;
    QVERIFY(!db.executionForOccurrence(id, day, stored));
    QVERIFY(!db.executionForOccurrence(id, day.addDays(1), stored));
    QVERIFY(!db.executionForOccurrence(id + 100, day, stored));
    QVERIFY(db.removeEvent(id));
    QVERIFY(commands.start({id, day}, at) == CommandResult::OccurrenceUnavailable);
    QVERIFY(!db.executionForOccurrence(id, day, stored));
}

void TestCalendarCommands::recurringKeysAndExceptions()
{
    EventManager db(":memory:", "cal02_commands_recurring");
    CalendarCommands commands(db);
    const int id = db.addEvent(fixture(RecurrenceType::Daily));
    QVERIFY(id > 0);
    const auto tomorrow = day.addDays(1);
    int moved = -1;
    QVERIFY(db.rescheduleOccurrence(id, tomorrow, day.addDays(2), QTime(14, 0), QTime(15, 0), &moved, at));
    QVERIFY(moved > 0);
    QVERIFY(!commands.contains({id, tomorrow}));
    QVERIFY(commands.start({id, tomorrow}, at.addDays(1)) == CommandResult::OccurrenceUnavailable);
    QVERIFY(commands.start({id, day}, at) == CommandResult::Success);
    QVERIFY(commands.complete({id, day.addDays(2)}, at.addDays(2)) == CommandResult::Success);
    EventExecution stored;
    QVERIFY(db.executionForOccurrence(id, day, stored));
    QVERIFY(stored.status == ExecutionStatus::Running);
    QVERIFY(!db.executionForOccurrence(id, tomorrow, stored));
    QVERIFY(db.executionForOccurrence(id, day.addDays(2), stored));
    QVERIFY(stored.status == ExecutionStatus::Completed);
}

void TestCalendarCommands::manualCompletion()
{
    EventManager db(":memory:", "cal02_commands_manual");
    CalendarCommands commands(db);
    const int id = db.addEvent(fixture());
    QVERIFY(id > 0);
    QVERIFY(commands.complete({id, day}, at) == CommandResult::Success);
    QVERIFY(commands.start({id, day}, at) == CommandResult::Rejected);
    EventExecution stored;
    QVERIFY(db.executionForOccurrence(id, day, stored));
    QVERIFY(stored.status == ExecutionStatus::Completed);
    QVERIFY(!stored.actualStart.isValid());
    QVERIFY(!stored.actualEnd.isValid());
}

QTEST_GUILESS_MAIN(TestCalendarCommands)
#include "test_calendar_commands.moc"
