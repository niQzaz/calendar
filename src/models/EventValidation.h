#pragma once

#include "Event.h"

// Pure validation for event writes. Existing stored data is not rewritten.
// An invalid recurrence end date represents an unlimited series.
enum class EventValidationError
{
    None,
    EmptyTitle,
    InvalidDate,
    InvalidStartTime,
    InvalidEndTime,
    InvalidTimeRange,
    InvalidRecurrenceType,
    InvalidRecurrenceInterval,
    InvalidRecurrenceEndDate
};

EventValidationError validateEvent(const Event &event);
