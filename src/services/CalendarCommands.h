#pragma once

#include "models/Execution.h"

class EventManager;

// A recurring event is identified by its template ID AND occurrence date.
struct OccurrenceKey
{
    int eventId = -1;
    QDate date;
    bool isValid() const { return eventId > 0 && date.isValid(); }
};

enum class CommandResult
{
    Success,
    InvalidOccurrence,
    InvalidTimestamp,
    OccurrenceUnavailable,
    Rejected
};

// Non-owning synchronous façade. Use on the EventManager's owning thread.
// EventManager remains the authority for persisted state transitions.
class CalendarCommands
{
public:
    explicit CalendarCommands(EventManager &manager) : m_manager(manager) {}
    NowSnapshot now(const QDate &date, const QDateTime &at,
                    int graceMinutes = kDefaultGracePeriodMinutes) const;
    bool contains(const OccurrenceKey &key) const;
    CommandResult start(const OccurrenceKey &key, const QDateTime &at);
    CommandResult complete(const OccurrenceKey &key, const QDateTime &at);

private:
    CommandResult validate(const OccurrenceKey &key, const QDateTime &at) const;
    EventManager &m_manager;
};
