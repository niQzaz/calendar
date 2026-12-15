#include <QtTest>
#include "models/EventValidation.h"
#include "services/EventManager.h"

namespace {
Event fixture()
{
    Event e;
    e.title = QStringLiteral("Synthetic event");
    e.date = QDate(2026, 12, 14);
    e.startTime = QTime(12, 7);
    e.endTime = QTime(12, 8);
    return e;
}
}

class TestEventValidation : public QObject
{
    Q_OBJECT
private slots:
    void validEvents();
    void invalidEvents_data();
    void invalidEvents();
    void validEditPreservesHistoryGuard();
};

void TestEventValidation::validEvents()
{
    EventManager db(":memory:", "cal02_validation_valid");
    auto e = fixture();
    QVERIFY(validateEvent(e) == EventValidationError::None);
    QVERIFY(db.addEvent(e) > 0);
    for (auto type : {RecurrenceType::Daily, RecurrenceType::Weekdays,
                      RecurrenceType::Weekly, RecurrenceType::Custom}) {
        e.recurrenceType = type;
        e.recurrenceInterval = 2;
        e.recurrenceEndDate = e.date;
        QVERIFY(validateEvent(e) == EventValidationError::None);
        QVERIFY(db.addEvent(e) > 0);
        e.recurrenceEndDate = QDate();
        QVERIFY(validateEvent(e) == EventValidationError::None);
    }
    e.startTime = QTime(23, 59);
    e.endTime = QTime(23, 59, 59);
    QVERIFY(validateEvent(e) == EventValidationError::None);
    QVERIFY(db.addEvent(e) > 0);
}

void TestEventValidation::invalidEvents_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("expected");
    using E = EventValidationError;
    QTest::newRow("blank-title") << 0 << int(E::EmptyTitle);
    QTest::newRow("invalid-date") << 1 << int(E::InvalidDate);
    QTest::newRow("invalid-start") << 2 << int(E::InvalidStartTime);
    QTest::newRow("invalid-end") << 3 << int(E::InvalidEndTime);
    QTest::newRow("zero-duration") << 4 << int(E::InvalidTimeRange);
    QTest::newRow("reversed-time") << 5 << int(E::InvalidTimeRange);
    QTest::newRow("unknown-recurrence") << 6 << int(E::InvalidRecurrenceType);
    QTest::newRow("zero-interval") << 7 << int(E::InvalidRecurrenceInterval);
    QTest::newRow("negative-interval") << 8 << int(E::InvalidRecurrenceInterval);
    QTest::newRow("end-before-anchor") << 9 << int(E::InvalidRecurrenceEndDate);
}

void TestEventValidation::invalidEvents()
{
    QFETCH(int, kind);
    QFETCH(int, expected);
    EventManager db(":memory:", "cal02_validation_invalid");
    const auto original = fixture();
    const int id = db.addEvent(original);
    QVERIFY(id > 0);
    Event invalid = original;
    invalid.id = id;
    switch (kind) {
    case 0: invalid.title = QStringLiteral("  "); break;
    case 1: invalid.date = QDate(); break;
    case 2: invalid.startTime = QTime(); break;
    case 3: invalid.endTime = QTime(); break;
    case 4: invalid.endTime = invalid.startTime; break;
    case 5: invalid.endTime = QTime(12, 6); break;
    case 6: invalid.recurrenceType = static_cast<RecurrenceType>(999); break;
    case 7: invalid.recurrenceType = RecurrenceType::Custom; invalid.recurrenceInterval = 0; break;
    case 8: invalid.recurrenceType = RecurrenceType::Custom; invalid.recurrenceInterval = -1; break;
    case 9: invalid.recurrenceType = RecurrenceType::Daily; invalid.recurrenceEndDate = invalid.date.addDays(-1); break;
    }
    QCOMPARE(int(validateEvent(invalid)), expected);
    QCOMPARE(db.addEvent(invalid), -1);
    QVERIFY(!db.updateEvent(invalid));
    QCOMPARE(db.eventsForDate(original.date).size(), qsizetype(1));
    Event saved;
    QVERIFY(db.eventById(id, saved));
    QCOMPARE(saved.title, original.title);
    QCOMPARE(saved.date, original.date);
    QCOMPARE(saved.startTime, original.startTime);
    QCOMPARE(saved.endTime, original.endTime);
    QVERIFY(saved.recurrenceType == original.recurrenceType);
    QCOMPARE(saved.recurrenceInterval, original.recurrenceInterval);
    QCOMPARE(saved.recurrenceEndDate, original.recurrenceEndDate);
}

void TestEventValidation::validEditPreservesHistoryGuard()
{
    EventManager db(":memory:", "cal02_validation_history");
    Event e = fixture();
    e.id = db.addEvent(e);
    QVERIFY(e.id > 0);
    QVERIFY(db.startOccurrence(e.id, e.date, QDateTime(e.date, e.startTime)));
    Event shifted = e;
    shifted.startTime = QTime(12, 6);
    QVERIFY(validateEvent(shifted) == EventValidationError::None);
    QVERIFY(!db.updateEvent(shifted));
    e.title = QStringLiteral("Renamed event");
    QVERIFY(db.updateEvent(e));
    Event saved;
    QVERIFY(db.eventById(e.id, saved));
    QCOMPARE(saved.title, e.title);
    QCOMPARE(saved.startTime, e.startTime);
    EventExecution execution;
    QVERIFY(db.executionForOccurrence(e.id, e.date, execution));
    QVERIFY(execution.status == ExecutionStatus::Running);
    QCOMPARE(execution.actualStart, QDateTime(e.date, e.startTime));
}

QTEST_GUILESS_MAIN(TestEventValidation)
#include "test_event_validation.moc"
