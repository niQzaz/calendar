#include "DemoController.h"
#include "services/CalendarCommands.h"
#include "ui/EventLayout.h"
#include <QDebug>
#include <QSqlDatabase>
#include <QVariantMap>

namespace {
int minuteOfDay(const QTime &time) { return time.hour() * 60 + time.minute(); }
QString statusLabel(ExecutionStatus status)
{
    switch (status) {
    case ExecutionStatus::Planned: return QStringLiteral("Запланировано");
    case ExecutionStatus::Running: return QStringLiteral("Выполняется");
    case ExecutionStatus::Completed: return QStringLiteral("Завершено");
    case ExecutionStatus::Missed: return QStringLiteral("Пропущено");
    case ExecutionStatus::Postponed: return QStringLiteral("Перенесено");
    case ExecutionStatus::Cancelled: return QStringLiteral("Отменено");
    }
    return {};
}
}

DemoController::DemoController(const QString &temporaryDatabasePath, QObject *parent)
    : QObject(parent), m_path(temporaryDatabasePath), m_timer(&m_settings)
{
    connect(&m_timer, &PomodoroTimer::tick, this, &DemoController::timerChanged);
    connect(&m_timer, &PomodoroTimer::modeChanged, this, &DemoController::timerChanged);
    connect(&m_timer, &PomodoroTimer::phaseElapsed, this, &DemoController::timerChanged);
}

bool DemoController::initialize()
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")))
        return false;
    m_db = std::make_unique<EventManager>(m_path, QStringLiteral("cal01_demo"));
    const int category = m_db->addCategory(Category{-1, QStringLiteral("Учёба"), QStringLiteral("#89b4fa")});
    if (category < 0) return false;
    auto add = [&](const QString &title, QTime start, QTime end, RecurrenceType type = RecurrenceType::None) {
        Event e;
        e.title = title; e.date = m_day; e.startTime = start; e.endTime = end;
        e.categoryId = category; e.recurrenceType = type;
        return m_db->addEvent(e);
    };
    m_done = add(QStringLiteral("Разминка"), QTime(8, 0), QTime(8, 25));
    m_primary = add(QStringLiteral("Математика"), QTime(10, 0), QTime(11, 15));
    m_series = add(QStringLiteral("Повторение"), QTime(10, 20), QTime(11, 0), RecurrenceType::Daily);
    const int later = add(QStringLiteral("Проект Calendar"), QTime(12, 7), QTime(13, 12));
    if (m_done < 0 || m_primary < 0 || m_series < 0 || later < 0) return false;
    if (!m_db->startOccurrence(m_done, m_day, QDateTime(m_day, QTime(8, 0))) ||
        !m_db->completeOccurrence(m_done, m_day, QDateTime(m_day, QTime(8, 25))) ||
        !m_db->incrementPomodoroCountForOccurrence(m_done, m_day)) return false;
    if (!m_db->rescheduleOccurrence(m_series, m_day.addDays(1), m_day.addDays(2),
                                    QTime(14, 0), QTime(14, 40), nullptr, m_demoNow)) return false;
    refresh();
    return m_rows.size() == 4;
}

void DemoController::refresh()
{
    m_snapshot = CalendarCommands(*m_db).now(m_day, m_demoNow);
    m_rows.clear();
    const auto slotsForDay = layoutEventsForDay(m_db->eventsForDate(m_day));
    for (const auto &slot : slotsForDay) {
        const Event &e = slot.event;
        for (const auto &item : m_snapshot.allForDate) {
            if (item.event.id != e.id || item.event.date != e.date) continue;
            const auto status = item.status;
            m_rows.append(QVariantMap{
                {QStringLiteral("eventId"), e.id},
                {QStringLiteral("date"), e.date.toString(Qt::ISODate)},
                {QStringLiteral("title"), e.title},
                {QStringLiteral("startMinute"), minuteOfDay(e.startTime)},
                {QStringLiteral("endMinute"), minuteOfDay(e.endTime)},
                {QStringLiteral("timeLabel"), e.startTime.toString("HH:mm") + QStringLiteral(" — ") + e.endTime.toString("HH:mm")},
                {QStringLiteral("lane"), slot.laneIndex},
                {QStringLiteral("lanes"), slot.laneCount},
                {QStringLiteral("status"), statusLabel(status)},
                {QStringLiteral("canStart"), status == ExecutionStatus::Planned || status == ExecutionStatus::Missed},
                {QStringLiteral("canComplete"), status == ExecutionStatus::Planned || status == ExecutionStatus::Missed || status == ExecutionStatus::Running},
                {QStringLiteral("pomodoros"), item.execution.pomodorosCompleted}
            });
            break;
        }
    }
    emit changed();
}

QString DemoController::currentTitle() const
{ return m_snapshot.hasCurrent ? m_snapshot.current.event.title : QStringLiteral("Нет текущей задачи"); }
QString DemoController::nextTitle() const
{ return m_snapshot.hasNext ? m_snapshot.next.event.title : QStringLiteral("Нет следующей задачи"); }
QString DemoController::timerText() const { return formatPomodoroTime(m_timer.remainingSeconds()); }
QString DemoController::timerMode() const
{
    switch (m_timer.mode()) {
    case PomodoroMode::Work: return QStringLiteral("Работа");
    case PomodoroMode::ShortBreak: return QStringLiteral("Короткий перерыв");
    case PomodoroMode::LongBreak: return QStringLiteral("Длинный перерыв");
    }
    return {};
}
bool DemoController::containsOccurrence(int id, const QString &date) const
{
    if (date != m_day.toString(Qt::ISODate)) return false;
    for (const auto &item : m_snapshot.allForDate)
        if (item.event.id == id && item.event.date == m_day) return true;
    return false;
}
bool DemoController::result(bool ok, const QString &success)
{
    m_message = ok ? success : QStringLiteral("Действие отклонено");
    refresh();
    return ok;
}
bool DemoController::startEvent(int id, const QString &date)
{
    return result(containsOccurrence(id, date) && CalendarCommands(*m_db).start({id, m_day}, m_demoNow) == CommandResult::Success,
                  QStringLiteral("Начато"));
}
bool DemoController::completeEvent(int id, const QString &date)
{
    return result(containsOccurrence(id, date) && CalendarCommands(*m_db).complete({id, m_day}, m_demoNow.addSecs(60)) == CommandResult::Success,
                  QStringLiteral("Завершено"));
}
bool DemoController::reopen()
{
    m_db.reset();
    m_db = std::make_unique<EventManager>(m_path, QStringLiteral("cal01_demo"));
    refresh();
    const bool ok = m_rows.size() == 4;
    m_message = ok ? QStringLiteral("Демо-база открыта повторно") : QStringLiteral("Ошибка открытия демо-базы");
    emit changed();
    return ok;
}
void DemoController::toggleTimer()
{
    if (m_timer.isRunning()) m_timer.pause(); else m_timer.start();
    emit timerChanged();
}
void DemoController::resetTimer() { m_timer.reset(); emit timerChanged(); }
void DemoController::nextPhase() { m_timer.startNextPhase(); emit timerChanged(); }

bool DemoController::smoke()
{
    const QString day = m_day.toString(Qt::ISODate);
    auto check = [](bool ok, const char *label) { if (!ok) qCritical() << "CAL01 smoke failed:" << label; return ok; };
    if (!check(m_snapshot.hasCurrent && m_snapshot.current.event.id == m_primary, "NOW") ||
        !check(m_snapshot.hasNext, "next") ||
        !check(!containsOccurrence(m_series, m_day.addDays(1).toString(Qt::ISODate)), "invalid date guard"))
        return false;
    for (const auto &event : m_db->eventsForDate(m_day.addDays(1)))
        if (event.id == m_series) return check(false, "recurrence exception");
    int overlap = 0;
    for (const auto &row : m_rows)
        if (row.toMap().value("lanes").toInt() == 2) ++overlap;
    if (!check(overlap == 2, "overlap layout") ||
        !check(!startEvent(-1, day), "invalid occurrence") ||
        !check(startEvent(m_primary, day), "start") ||
        !check(!startEvent(m_primary, day), "duplicate start") ||
        !check(completeEvent(m_primary, day), "complete") ||
        !check(!completeEvent(m_primary, day), "duplicate complete") ||
        !check(reopen(), "reopen"))
        return false;
    EventExecution execution;
    if (!check(m_db->executionForOccurrence(m_primary, m_day, execution) &&
               execution.status == ExecutionStatus::Completed &&
               execution.actualStart.secsTo(execution.actualEnd) == 60, "persisted execution") ||
        !check(m_db->pomodoroCountForOccurrence(m_done, m_day) == 1, "persisted pomodoro"))
        return false;

    // Clock lambdas remain valid until restored; no real 25-minute delay.
    qint64 wall = 1000000000, mono = 0;
    m_timer.setClocks([&] { return wall; }, [&] { return mono; });
    m_timer.startFresh();
    wall += 1000; mono += 1000; m_timer.poll();
    const bool tick = m_timer.remainingSeconds() == 1499;
    m_timer.pause();
    wall += 5000; mono += 5000;
    const bool paused = m_timer.remainingSeconds() == 1499;
    m_timer.start();
    wall += 1499000; m_timer.poll(); // simulate suspend
    const bool finished = m_timer.isPhaseElapsed() && m_timer.completedPomodoros() == 1;
    m_timer.reset();
    m_timer.setClocks([] { return QDateTime::currentMSecsSinceEpoch(); }, [] { return qint64(0); });
    // Smoke process exits immediately; never use the above synthetic clock for UI.
    return check(tick && paused && finished, "timer clocks/pause/suspend");
}
