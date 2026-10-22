#include "PomodoroTimer.h"
#include "AppSettings.h"

#include <QDateTime>
#include <algorithm>
#include <utility>

namespace {

// Как часто QTimer опрашивает часы. Сам по себе отсчёт от этого не зависит
// (остаток считается по прошедшему времени), интервал влияет только на
// то, как быстро обновляется отображение и фиксируется ноль.
constexpr int kPollIntervalMs = 250;

// Насколько настенные часы должны "обогнать" монотонные между двумя опросами,
// чтобы считать это сном/переводом часов вперёд, а не погрешностью.
constexpr qint64 kClockJumpToleranceMs = 1000;

// Секунды вверх: 1500 мс -> 2, 0 -> 0, -500 мс -> 0, -1000 мс -> -1.
// Так "00:00" показывается первую секунду после нуля, а "-00:01" - когда
// прошла целая секунда овертайма.
int ceilSeconds(qint64 ms)
{
    return ms >= 0 ? static_cast<int>((ms + 999) / 1000)
                   : -static_cast<int>((-ms) / 1000);
}

} // namespace

QString formatPomodoroTime(int totalSeconds)
{
    const bool negative = totalSeconds < 0;
    const int absoluteSeconds = negative ? -totalSeconds : totalSeconds;
    const int minutes = absoluteSeconds / 60;
    const int seconds = absoluteSeconds % 60;
    return QString("%1%2:%3")
        .arg(negative ? QStringLiteral("-") : QString())
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

PomodoroTimer::PomodoroTimer(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_timer(new QTimer(this))
{
    m_monotonic.start();
    m_wallClock = []() { return QDateTime::currentMSecsSinceEpoch(); };
    m_monotonicClock = [this]() { return m_monotonic.elapsed(); };

    resetPhaseState();
    m_lastEmittedSeconds = remainingSeconds();

    m_timer->setInterval(kPollIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &PomodoroTimer::poll);
}

int PomodoroTimer::durationForMode(PomodoroMode mode) const
{
    switch (mode) {
    case PomodoroMode::Work:
        return m_settings->workMinutes() * 60;
    case PomodoroMode::ShortBreak:
        return m_settings->shortBreakMinutes() * 60;
    case PomodoroMode::LongBreak:
        return m_settings->longBreakMinutes() * 60;
    }
    return m_settings->workMinutes() * 60;
}

int PomodoroTimer::remainingSeconds() const
{
    return ceilSeconds(m_phaseLengthMs - m_consumedMs);
}

bool PomodoroTimer::isRunning() const
{
    return m_timer->isActive();
}

void PomodoroTimer::setClocks(Clock wallClockMs, Clock monotonicClockMs)
{
    m_wallClock = std::move(wallClockMs);
    m_monotonicClock = std::move(monotonicClockMs);

    // Если таймер уже идёт, опорные значения должны быть из НОВЫХ часов,
    // иначе первая же разница получилась бы между разными источниками.
    m_lastWallMs = m_wallClock();
    m_lastMonotonicMs = m_monotonicClock();
}

void PomodoroTimer::start()
{
    if (m_timer->isActive())
        return;

    m_lastWallMs = m_wallClock();
    m_lastMonotonicMs = m_monotonicClock();
    m_timer->start();
}

void PomodoroTimer::pause()
{
    if (!m_timer->isActive())
        return;

    poll(); // учесть время с последнего опроса (оно уже прошло)
    m_timer->stop();
}

void PomodoroTimer::reset()
{
    m_timer->stop();
    resetPhaseState();
    emitTick(true);
}

void PomodoroTimer::startFresh()
{
    m_timer->stop();
    switchToMode(PomodoroMode::Work);
    start();
}

bool PomodoroTimer::startNextPhase()
{
    PomodoroMode next;

    if (m_mode == PomodoroMode::Work) {
        // Перерыв после рабочей фазы - только когда она реально завершена.
        if (!m_zeroReached)
            return false;

        const bool timeForLongBreak = (m_completedPomodoros % kPomodorosUntilLongBreak == 0);
        next = timeForLongBreak ? PomodoroMode::LongBreak : PomodoroMode::ShortBreak;
    } else {
        next = PomodoroMode::Work; // перерыв можно пропустить в любой момент
    }

    // Переход ничего не запускает: отсчёт стартует только по start().
    m_timer->stop();
    switchToMode(next);
    return true;
}

void PomodoroTimer::poll()
{
    if (!m_timer->isActive())
        return;

    // Сколько прошло с прошлого опроса по двум независимым источникам.
    // Монотонные часы не зависят от перевода настенных, но на Linux не идут
    // во время сна; настенные идут и во сне, но их могут перевести.
    //  - обычный ход: оба почти равны - берём монотонные (точные, без шума);
    //  - сон или перевод вперёд: настенные заметно обогнали - засчитываем их;
    //  - перевод назад: настенная разница меньше - берём монотонные, поэтому
    //    таймер не встаёт и остаток не растёт.
    // m_consumedMs поэтому только растёт.
    const qint64 wallNow = m_wallClock();
    const qint64 monotonicNow = m_monotonicClock();
    const qint64 wallDelta = wallNow - m_lastWallMs;
    const qint64 monotonicDelta = std::max<qint64>(0, monotonicNow - m_lastMonotonicMs);
    m_lastWallMs = wallNow;
    m_lastMonotonicMs = monotonicNow;

    m_consumedMs += (wallDelta > monotonicDelta + kClockJumpToleranceMs) ? wallDelta : monotonicDelta;

    emitTick(false);

    // Достижение нуля фиксируется ровно один раз за фазу: флаг выставляется
    // ДО эмиссии сигналов и больше не сбрасывается опросами или скачками
    // часов - только reset()/startFresh()/startNextPhase().
    if (!m_zeroReached && m_consumedMs >= m_phaseLengthMs) {
        m_zeroReached = true;

        if (m_mode == PomodoroMode::Work) {
            m_completedPomodoros++;
            emit pomodoroCompleted(m_completedPomodoros);
        }
        emit phaseElapsed(m_mode);
    }
}

void PomodoroTimer::resetPhaseState()
{
    m_phaseLengthMs = static_cast<qint64>(durationForMode(m_mode)) * 1000;
    m_consumedMs = 0;
    m_zeroReached = false;
}

void PomodoroTimer::switchToMode(PomodoroMode mode)
{
    m_mode = mode;
    resetPhaseState();
    emit modeChanged(m_mode);
    emitTick(true);
}

void PomodoroTimer::emitTick(bool force)
{
    const int seconds = remainingSeconds();
    if (!force && seconds == m_lastEmittedSeconds)
        return;

    m_lastEmittedSeconds = seconds;
    emit tick(seconds);
}
