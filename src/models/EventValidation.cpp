#include "EventValidation.h"

EventValidationError validateEvent(const Event &event)
{
    if (event.title.trimmed().isEmpty())
        return EventValidationError::EmptyTitle;
    if (!event.date.isValid())
        return EventValidationError::InvalidDate;
    if (!event.startTime.isValid())
        return EventValidationError::InvalidStartTime;
    if (!event.endTime.isValid())
        return EventValidationError::InvalidEndTime;
    if (event.startTime >= event.endTime)
        return EventValidationError::InvalidTimeRange;

    switch (event.recurrenceType) {
    case RecurrenceType::None:
    case RecurrenceType::Daily:
    case RecurrenceType::Weekdays:
    case RecurrenceType::Weekly:
        break;
    case RecurrenceType::Custom:
        if (event.recurrenceInterval < 1)
            return EventValidationError::InvalidRecurrenceInterval;
        break;
    default:
        return EventValidationError::InvalidRecurrenceType;
    }

    if (event.recurrenceEndDate.isValid() && event.recurrenceEndDate < event.date)
        return EventValidationError::InvalidRecurrenceEndDate;
    return EventValidationError::None;
}
