// Тесты для services/PomodoroTimer.h (Stage D3a).
//
// Время подменяется двумя фейковыми часами (настенные и монотонные), а опрос
// выполняется вызовом poll() напрямую - ни один тест не ждёт реального времени
// и не запускает цикл событий. Реальный QTimer внутри PomodoroTimer при этом
// "запущен", но так и не срабатывает.
//
// AppSettings читает QSettings, поэтому хранилище перенаправляется во
// временную папку: тест не зависит от настроек пользователя и не пишет в них.

#include <QtTest>
#include <QSettings>
#include <QTemporaryDir>

#include "services/AppSettings.h"
#include "services/PomodoroTimer.h"

class TestPomodoroTimer : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    // --- Состояние и отсчёт ---
    void initialState();
    void countdownFollowsElapsedTime();
    void tickIsEmittedOnlyWhenDisplayedSecondChanges();

    // --- Ноль и овертайм ---
    void zeroIsReachedExactlyOnce();
    void workKeepsRunningInOvertimeWithoutSwitching();
    void overtimeRemainingIsNegative();

    // --- Системные часы ---
    void sleepJumpCountsOnceAndStaysInOvertime();
    void forwardClockJumpShortensRemaining();
    void backwardClockJumpNeverIncreasesRemaining();
    void forwardThenBackwardJumpNeverIncreasesRemaining();
    void backwardJumpAfterZeroDoesNotRefire();
    void alternatingJumpsAroundZeroFireOnce();
    void backwardJumpAfterSleepCountsOnlyMonotonicTime();

    // --- Пауза ---
    void pauseFreezesRemainingAndIgnoresClockJumps();
    void pauseAccountsForTimeSinceLastPoll();
    void pauseInOvertimeKeepsNegativeRemaining();

    // --- Переходы между фазами ---
    void startNextPhase_workBeforeZeroIsRejected();
    void startNextPhase_workAfterZeroGoesToBreakWithoutStarting();
    void startNextPhase_breakToWorkAnytimeWithoutStarting();
    void startNextPhase_longBreakAfterFourthPomodoro();
    void breakReachingZeroFiresOnceAndStaysInOvertime();
    void counterSurvivesPhaseTransitions();

    // --- reset() и startFresh() ---
    void reset_afterZeroThenFullCycleCreditsExactlyOnce();
    void reset_whileRunningInOvertimeStopsTimer();
    void startFresh_doesNotEmitCompletionOrPhaseElapsed();
    void startFresh_fromOvertimeClearsFlagButKeepsCounter();

    // --- Форматирование ---
    void formatPomodoroTime_handlesNegativeValues();

private:
    // Сдвигает оба фейковых источника времени и опрашивает таймер.
    void advance(qint64 wallMs, qint64 monotonicMs)
    {
        m_wall += wallMs;
        m_mono += monotonicMs;
        m_timer->poll();
    }
    // Обычный ход времени: настенные и монотонные идут одинаково.
    void tickMs(qint64 ms) { advance(ms, ms); }

    QTemporaryDir m_settingsDir;
    AppSettings *m_settings = nullptr;
    PomodoroTimer *m_timer = nullptr;

    qint64 m_wall = 0;
    qint64 m_mono = 0;

    QVector<int> m_ticks;
    int m_modeChangedCount = 0;
    int m_completedCount = 0;
    QVector<PomodoroMode> m_phaseElapsed;
};

void TestPomodoroTimer::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void TestPomodoroTimer::init()
{
    m_settings = new AppSettings;
    m_settings->setWorkMinutes(25);
    m_settings->setShortBreakMinutes(5);
    m_settings->setLongBreakMinutes(15);

    m_wall = 1000000000000LL;
    m_mono = 0;
    m_ticks.clear();
    m_modeChangedCount = 0;
    m_completedCount = 0;
    m_phaseElapsed.clear();

    m_timer = new PomodoroTimer(m_settings);
    m_timer->setClocks([this]() { return m_wall; }, [this]() { return m_mono; });

    connect(m_timer, &PomodoroTimer::tick, this, [this](int seconds) { m_ticks.append(seconds); });
    connect(m_timer, &PomodoroTimer::modeChanged, this, [this](PomodoroMode) { ++m_modeChangedCount; });
    connect(m_timer, &PomodoroTimer::pomodoroCompleted, this, [this](int) { ++m_completedCount; });
    connect(m_timer, &PomodoroTimer::phaseElapsed, this,
            [this](PomodoroMode mode) { m_phaseElapsed.append(mode); });
}

void TestPomodoroTimer::cleanup()
{
    delete m_timer;
    m_timer = nullptr;
    delete m_settings;
    m_settings = nullptr;
}

// ---------------------------------------------------------------------------
// Состояние и отсчёт
// ---------------------------------------------------------------------------

void TestPomodoroTimer::initialState()
{
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60);
    QCOMPARE(m_timer->completedPomodoros(), 0);
    QVERIFY(!m_timer->isRunning());
    QVERIFY(!m_timer->isPhaseElapsed());
}

void TestPomodoroTimer::countdownFollowsElapsedTime()
{
    m_timer->start();
    QVERIFY(m_timer->isRunning());

    tickMs(1000);
    QCOMPARE(m_timer->remainingSeconds(), 1499);

    tickMs(500); // 1.5 с - секунды округляются вверх
    QCOMPARE(m_timer->remainingSeconds(), 1499);

    tickMs(10 * 60 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), 1499 - 600);
}

void TestPomodoroTimer::tickIsEmittedOnlyWhenDisplayedSecondChanges()
{
    m_timer->start();
    m_ticks.clear();

    tickMs(100);
    tickMs(100);
    tickMs(100);
    QVERIFY(m_ticks.isEmpty()); // 1499.7 с до нуля - всё ещё "25:00"

    tickMs(700); // ровно 1 с с начала
    QCOMPARE(m_ticks.size(), 1);
    QCOMPARE(m_ticks[0], 1499);
}

// ---------------------------------------------------------------------------
// Ноль и овертайм
// ---------------------------------------------------------------------------

void TestPomodoroTimer::zeroIsReachedExactlyOnce()
{
    m_timer->start();
    tickMs(25 * 60 * 1000 - 1);
    QCOMPARE(m_completedCount, 0); // за миллисекунду до нуля - ещё нет
    QVERIFY(!m_timer->isPhaseElapsed());

    tickMs(1); // ровно ноль
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
    QCOMPARE(m_phaseElapsed[0], PomodoroMode::Work);
    QVERIFY(m_timer->isPhaseElapsed());

    // Повторные опросы (в том числе с нулевой дельтой) ничего не добавляют.
    for (int i = 0; i < 20; ++i)
        tickMs(i % 3 == 0 ? 0 : 250);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
}

void TestPomodoroTimer::workKeepsRunningInOvertimeWithoutSwitching()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);

    // Фаза не закончилась сама: режим тот же, таймер идёт, перерыв не начался.
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QVERIFY(m_timer->isRunning());
    QCOMPARE(m_modeChangedCount, 0);

    tickMs(60 * 1000);
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QVERIFY(m_timer->isRunning());
    QCOMPARE(m_modeChangedCount, 0);
}

void TestPomodoroTimer::overtimeRemainingIsNegative()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), 0);

    tickMs(5 * 60 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), -300);
    QCOMPARE(formatPomodoroTime(m_timer->remainingSeconds()), QStringLiteral("-05:00"));

    QCOMPARE(m_completedCount, 1); // овертайм ничего не начисляет повторно
    QCOMPARE(m_phaseElapsed.size(), 1);
}

// ---------------------------------------------------------------------------
// Системные часы
// ---------------------------------------------------------------------------

void TestPomodoroTimer::sleepJumpCountsOnceAndStaysInOvertime()
{
    m_timer->start();

    // Сон на час: настенные часы ушли на час вперёд, монотонные - на секунду.
    advance(3600 * 1000, 1000);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60 - 3600);

    tickMs(1000);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
}

void TestPomodoroTimer::forwardClockJumpShortensRemaining()
{
    m_timer->start();
    advance(10 * 60 * 1000, 1000); // перевод вперёд на 10 минут
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60 - 10 * 60);
    QCOMPARE(m_completedCount, 0);
}

void TestPomodoroTimer::backwardClockJumpNeverIncreasesRemaining()
{
    m_timer->start();
    tickMs(10 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), 1490);

    // Часы переведены на 5 минут назад; монотонные прошли 1 секунду.
    const int before = m_timer->remainingSeconds();
    advance(-5 * 60 * 1000, 1000);
    QVERIFY(m_timer->remainingSeconds() <= before);
    QCOMPARE(m_timer->remainingSeconds(), 1489); // по монотонным, а не +5 минут

    // Таймер не встал: дальше идёт обычным ходом.
    tickMs(1000);
    QCOMPARE(m_timer->remainingSeconds(), 1488);
}

void TestPomodoroTimer::forwardThenBackwardJumpNeverIncreasesRemaining()
{
    m_timer->start();
    advance(10 * 60 * 1000, 1000);
    const int afterForward = m_timer->remainingSeconds();
    QCOMPARE(afterForward, 900);

    advance(-10 * 60 * 1000, 1000);
    QVERIFY(m_timer->remainingSeconds() <= afterForward);
    QCOMPARE(m_timer->remainingSeconds(), 899);
}

void TestPomodoroTimer::backwardJumpAfterZeroDoesNotRefire()
{
    m_timer->start();
    tickMs(25 * 60 * 1000 + 30 * 1000); // 30 секунд овертайма
    QCOMPARE(m_completedCount, 1);
    const int before = m_timer->remainingSeconds();
    QCOMPARE(before, -30);

    advance(-3600 * 1000, 1000); // час назад
    QVERIFY(m_timer->remainingSeconds() <= before); // остаток остался отрицательным и не вырос
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
    QVERIFY(m_timer->isPhaseElapsed());
}

void TestPomodoroTimer::alternatingJumpsAroundZeroFireOnce()
{
    m_timer->start();
    tickMs(1499 * 1000); // за секунду до нуля
    QCOMPARE(m_completedCount, 0);

    advance(-100 * 1000, 500);  // назад: считается 0.5 с
    advance(50 * 1000, 500);    // вперёд на 50 с: пересекаем ноль
    QCOMPARE(m_completedCount, 1);

    advance(-50 * 1000, 500);
    advance(50 * 1000, 500);
    advance(-50 * 1000, 500);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
}

void TestPomodoroTimer::backwardJumpAfterSleepCountsOnlyMonotonicTime()
{
    // Документированное ограничение: если после сна настенные часы оказались
    // РАНЬШЕ, чем до него, засчитывается только монотонное время (на Linux оно
    // во сне не идёт), то есть сон не учитывается.
    m_timer->start();
    tickMs(10 * 1000);
    advance(-3600 * 1000, 2000); // "проснулись" с часами на час раньше
    QCOMPARE(m_timer->remainingSeconds(), 1500 - 10 - 2);
    QCOMPARE(m_completedCount, 0);
}

// ---------------------------------------------------------------------------
// Пауза
// ---------------------------------------------------------------------------

void TestPomodoroTimer::pauseFreezesRemainingAndIgnoresClockJumps()
{
    m_timer->start();
    tickMs(10 * 1000);
    m_timer->pause();
    QCOMPARE(m_timer->remainingSeconds(), 1490);
    QVERIFY(!m_timer->isRunning());

    // Любые скачки часов во время паузы не влияют (таймер не опрашивается).
    advance(3600 * 1000, 3600 * 1000);
    advance(-7200 * 1000, 1000);
    QCOMPARE(m_timer->remainingSeconds(), 1490);

    m_timer->start();
    QCOMPARE(m_timer->remainingSeconds(), 1490); // возобновление не меняет остаток
    tickMs(10 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), 1480);
    QCOMPARE(m_completedCount, 0);
}

void TestPomodoroTimer::pauseAccountsForTimeSinceLastPoll()
{
    m_timer->start();
    m_wall += 2000; // время прошло, но poll() ещё не вызывался
    m_mono += 2000;
    m_timer->pause();
    QCOMPARE(m_timer->remainingSeconds(), 1498);
    QVERIFY(!m_timer->isRunning());
}

void TestPomodoroTimer::pauseInOvertimeKeepsNegativeRemaining()
{
    m_timer->start();
    tickMs(25 * 60 * 1000 + 30 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), -30);

    m_timer->pause();
    advance(100 * 1000, 100 * 1000);
    m_timer->start();
    QCOMPARE(m_timer->remainingSeconds(), -30);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
}

// ---------------------------------------------------------------------------
// Переходы между фазами
// ---------------------------------------------------------------------------

void TestPomodoroTimer::startNextPhase_workBeforeZeroIsRejected()
{
    m_timer->start();
    tickMs(10 * 1000);

    QVERIFY(!m_timer->startNextPhase());
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QVERIFY(m_timer->isRunning());          // отказ ничего не остановил
    QCOMPARE(m_timer->remainingSeconds(), 1490);
    QCOMPARE(m_modeChangedCount, 0);
}

void TestPomodoroTimer::startNextPhase_workAfterZeroGoesToBreakWithoutStarting()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QVERIFY(m_timer->isPhaseElapsed());

    QVERIFY(m_timer->startNextPhase());
    QCOMPARE(m_timer->mode(), PomodoroMode::ShortBreak);
    QCOMPARE(m_timer->remainingSeconds(), 5 * 60);
    QVERIFY(!m_timer->isRunning());         // отсчёт НЕ запущен
    QCOMPARE(m_modeChangedCount, 1);
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QCOMPARE(m_phaseElapsed.size(), 1);     // переход не считается завершением фазы

    // Пока не нажат Start, время не идёт.
    advance(5000, 5000);
    QCOMPARE(m_timer->remainingSeconds(), 5 * 60);
    QVERIFY(!m_timer->isRunning());
}

void TestPomodoroTimer::startNextPhase_breakToWorkAnytimeWithoutStarting()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QVERIFY(m_timer->startNextPhase()); // -> ShortBreak
    m_timer->start();
    tickMs(10 * 1000);                  // перерыв ещё не закончился

    QVERIFY(m_timer->startNextPhase()); // пропуск перерыва допустим
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60);
    QVERIFY(!m_timer->isRunning());
    QCOMPARE(m_phaseElapsed.size(), 1);     // пропущенный перерыв - не завершение фазы
    QCOMPARE(m_timer->completedPomodoros(), 1);
}

void TestPomodoroTimer::startNextPhase_longBreakAfterFourthPomodoro()
{
    for (int i = 1; i <= 4; ++i) {
        m_timer->startFresh();
        tickMs(25 * 60 * 1000);
        QVERIFY(m_timer->startNextPhase());
        QCOMPARE(m_timer->mode(), i == 4 ? PomodoroMode::LongBreak : PomodoroMode::ShortBreak);
        QCOMPARE(m_timer->completedPomodoros(), i);
        QVERIFY(!m_timer->isRunning());
    }
    QCOMPARE(m_timer->remainingSeconds(), 15 * 60);
}

void TestPomodoroTimer::breakReachingZeroFiresOnceAndStaysInOvertime()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QVERIFY(m_timer->startNextPhase());
    m_timer->start();
    tickMs(5 * 60 * 1000);

    QCOMPARE(m_phaseElapsed.size(), 2);
    QCOMPARE(m_phaseElapsed[1], PomodoroMode::ShortBreak);
    QCOMPARE(m_completedCount, 1);              // перерыв pomodoro не начисляет
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QCOMPARE(m_timer->mode(), PomodoroMode::ShortBreak); // сам на Work не переключился
    QVERIFY(m_timer->isRunning());
    QCOMPARE(m_timer->remainingSeconds(), 0);

    tickMs(60 * 1000);
    QCOMPARE(m_timer->remainingSeconds(), -60);
    QCOMPARE(m_phaseElapsed.size(), 2);
    QCOMPARE(m_timer->mode(), PomodoroMode::ShortBreak);
}

void TestPomodoroTimer::counterSurvivesPhaseTransitions()
{
    // Work -> ноль -> перерыв -> Work -> ноль: счётчик накапливается и не
    // сбрасывается ни переходами, ни startFresh().
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QCOMPARE(m_timer->completedPomodoros(), 1);

    QVERIFY(m_timer->startNextPhase());
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QVERIFY(m_timer->startNextPhase()); // обратно к работе
    QCOMPARE(m_timer->completedPomodoros(), 1);

    m_timer->start();
    tickMs(25 * 60 * 1000);
    QCOMPARE(m_timer->completedPomodoros(), 2);
    QCOMPARE(m_completedCount, 2);

    m_timer->startFresh();
    QCOMPARE(m_timer->completedPomodoros(), 2);
}

// ---------------------------------------------------------------------------
// reset() и startFresh()
// ---------------------------------------------------------------------------

void TestPomodoroTimer::reset_afterZeroThenFullCycleCreditsExactlyOnce()
{
    m_timer->start();
    tickMs(25 * 60 * 1000);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);

    // Reset начинает ту же фазу заново и сам ничего не начисляет.
    m_timer->reset();
    QVERIFY(!m_timer->isRunning());
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60);
    QVERIFY(!m_timer->isPhaseElapsed());
    QCOMPARE(m_timer->completedPomodoros(), 1);

    // Опросы остановленного таймера (и "сброшенный флаг") не начисляют.
    for (int i = 0; i < 10; ++i)
        advance(1000, 1000);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);

    // Пока новая рабочая сессия не завершена, перерыв недоступен.
    QVERIFY(!m_timer->startNextPhase());

    // Новая сессия: за секунду до нуля - ещё ничего.
    m_timer->start();
    tickMs(25 * 60 * 1000 - 1000);
    QCOMPARE(m_completedCount, 1);

    // Ноль новой сессии - ровно +1.
    tickMs(1000);
    QCOMPARE(m_completedCount, 2);
    QCOMPARE(m_timer->completedPomodoros(), 2);
    QCOMPARE(m_phaseElapsed.size(), 2);

    // Повторные опросы и овертайм после этого - без нового начисления.
    tickMs(0);
    tickMs(1000);
    tickMs(60 * 1000);
    QCOMPARE(m_completedCount, 2);
    QCOMPARE(m_phaseElapsed.size(), 2);

    // Теперь перерыв доступен.
    QVERIFY(m_timer->startNextPhase());
    QCOMPARE(m_timer->mode(), PomodoroMode::ShortBreak);
    QVERIFY(!m_timer->isRunning());
}

void TestPomodoroTimer::reset_whileRunningInOvertimeStopsTimer()
{
    m_timer->start();
    tickMs(25 * 60 * 1000 + 10 * 1000);
    QVERIFY(m_timer->isRunning());

    m_timer->reset();
    QVERIFY(!m_timer->isRunning());
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), 1);
}

void TestPomodoroTimer::startFresh_doesNotEmitCompletionOrPhaseElapsed()
{
    // Именно startFresh() раньше порождал ложное уведомление "Break finished":
    // он эмитит modeChanged (только для отображения), но не phaseElapsed.
    m_timer->startFresh();
    QVERIFY(m_timer->isRunning());
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QCOMPARE(m_completedCount, 0);
    QVERIFY(m_phaseElapsed.isEmpty());

    tickMs(5 * 1000);
    QVERIFY(m_phaseElapsed.isEmpty());
    QCOMPARE(m_completedCount, 0);
}

void TestPomodoroTimer::startFresh_fromOvertimeClearsFlagButKeepsCounter()
{
    m_timer->start();
    tickMs(25 * 60 * 1000 + 100 * 1000);
    QCOMPARE(m_completedCount, 1);
    const int phaseEventsBefore = m_phaseElapsed.size();

    m_timer->startFresh();
    QCOMPARE(m_timer->mode(), PomodoroMode::Work);
    QCOMPARE(m_timer->remainingSeconds(), 25 * 60);
    QVERIFY(m_timer->isRunning());
    QVERIFY(!m_timer->isPhaseElapsed());
    QCOMPARE(m_timer->completedPomodoros(), 1);
    QCOMPARE(m_completedCount, 1);
    QCOMPARE(m_phaseElapsed.size(), phaseEventsBefore);

    tickMs(25 * 60 * 1000); // новая сессия засчитывается, когда реально закончится
    QCOMPARE(m_completedCount, 2);
}

// ---------------------------------------------------------------------------
// Форматирование
// ---------------------------------------------------------------------------

void TestPomodoroTimer::formatPomodoroTime_handlesNegativeValues()
{
    QCOMPARE(formatPomodoroTime(1500), QStringLiteral("25:00"));
    QCOMPARE(formatPomodoroTime(59), QStringLiteral("00:59"));
    QCOMPARE(formatPomodoroTime(0), QStringLiteral("00:00"));
    QCOMPARE(formatPomodoroTime(-1), QStringLiteral("-00:01"));
    QCOMPARE(formatPomodoroTime(-59), QStringLiteral("-00:59"));
    QCOMPARE(formatPomodoroTime(-300), QStringLiteral("-05:00"));
    QCOMPARE(formatPomodoroTime(3661), QStringLiteral("61:01"));
    QCOMPARE(formatPomodoroTime(-3601), QStringLiteral("-60:01"));
}

// Без GUI: тест не создаёт окон, а QGuiApplication на машине без дисплея упал бы.
QTEST_GUILESS_MAIN(TestPomodoroTimer)
#include "test_pomodoro_timer.moc"
