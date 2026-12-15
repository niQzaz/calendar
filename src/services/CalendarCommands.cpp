#include "CalendarCommands.h"
#include "EventManager.h"

NowSnapshot CalendarCommands::now(const QDate &date, const QDateTime &at, int graceMinutes) const
{
    return m_manager.nowSnapshot(date, at, graceMinutes);
}

bool CalendarCommands::contains(const OccurrenceKey &key) const
{
    if (!key.isValid())
        return false;
    for (const auto &event : m_manager.eventsForDate(key.date)) {
        if (event.id == key.eventId && event.date == key.date)
            return true;
    }
    return false;
}

CommandResult CalendarCommands::validate(const OccurrenceKey &key, const QDateTime &at) const
{
    if (!key.isValid())
        return CommandResult::InvalidOccurrence;
    if (!at.isValid())
        return CommandResult::InvalidTimestamp;
    if (!contains(key))
        return CommandResult::OccurrenceUnavailable;
    return CommandResult::Success;
}

CommandResult CalendarCommands::start(const OccurrenceKey &key, const QDateTime &at)
{
    const auto result = validate(key, at);
    if (result != CommandResult::Success)
        return result;
    return m_manager.startOccurrence(key.eventId, key.date, at)
        ? CommandResult::Success : CommandResult::Rejected;
}

CommandResult CalendarCommands::complete(const OccurrenceKey &key, const QDateTime &at)
{
    const auto result = validate(key, at);
    if (result != CommandResult::Success)
        return result;
    return m_manager.completeOccurrence(key.eventId, key.date, at)
        ? CommandResult::Success : CommandResult::Rejected;
}
