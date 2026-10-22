#include "PomodoroWidget.h"
#include "services/NotificationService.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

PomodoroWidget::PomodoroWidget(AppSettings *settings, NotificationService *notificationService, QWidget *parent)
    : QWidget(parent)
    , m_timer(new PomodoroTimer(settings, this))
    , m_notificationService(notificationService)
{
    m_currentTaskLabel = new QLabel("No task selected", this);
    m_currentTaskLabel->setAlignment(Qt::AlignCenter);
    m_currentTaskLabel->setWordWrap(true);
    m_currentTaskLabel->setObjectName("currentTaskLabel");

    m_modeLabel = new QLabel(this);
    m_modeLabel->setAlignment(Qt::AlignCenter);
    m_modeLabel->setObjectName("pomodoroModeLabel");

    m_timeLabel = new QLabel(this);
    m_timeLabel->setAlignment(Qt::AlignCenter);
    m_timeLabel->setObjectName("pomodoroTimeLabel");

    m_completedLabel = new QLabel(this);
    m_completedLabel->setAlignment(Qt::AlignCenter);
    m_completedLabel->setObjectName("pomodoroCompletedLabel");

    m_startCurrentTaskButton = new QPushButton("Start Current Task", this);
    m_startButton = new QPushButton("Start", this);
    m_pauseButton = new QPushButton("Pause", this);
    m_resetButton = new QPushButton("Reset", this);
    m_pauseButton->setEnabled(false);
    m_nextPhaseButton = new QPushButton("Take break", this);

    auto *buttonsLayout = new QHBoxLayout();
    buttonsLayout->addWidget(m_startCurrentTaskButton);
    buttonsLayout->addWidget(m_startButton);
    buttonsLayout->addWidget(m_pauseButton);
    buttonsLayout->addWidget(m_resetButton);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->addStretch();
    rootLayout->addWidget(m_currentTaskLabel);
    rootLayout->addWidget(m_modeLabel);
    rootLayout->addWidget(m_timeLabel);
    rootLayout->addLayout(buttonsLayout);
    rootLayout->addWidget(m_nextPhaseButton);
    rootLayout->addWidget(m_completedLabel);
    rootLayout->addStretch();

    connect(m_timer, &PomodoroTimer::tick, this, &PomodoroWidget::onTick);
    connect(m_timer, &PomodoroTimer::modeChanged, this, &PomodoroWidget::onModeChanged);
    connect(m_timer, &PomodoroTimer::pomodoroCompleted, this, &PomodoroWidget::onPomodoroCompleted);
    connect(m_timer, &PomodoroTimer::phaseElapsed, this, &PomodoroWidget::onPhaseElapsed);

    connect(m_startCurrentTaskButton, &QPushButton::clicked, this, &PomodoroWidget::startCurrentTaskRequested);
    connect(m_startButton, &QPushButton::clicked, this, &PomodoroWidget::toggleStartPause);
    connect(m_pauseButton, &QPushButton::clicked, this, &PomodoroWidget::toggleStartPause);
    connect(m_resetButton, &QPushButton::clicked, this, [this]() {
        m_timer->reset();
        setRunningButtonsState(false);
        updateNextPhaseButton(); // reset начинает фазу заново - флаг завершения сброшен
    });
    connect(m_nextPhaseButton, &QPushButton::clicked, this, [this]() {
        // Переключает режим вручную и НЕ запускает отсчёт (запуск - Start).
        // Допустимость проверяет сам PomodoroTimer; modeChanged обновит
        // подписи и кнопки через updateModeDisplay().
        m_timer->startNextPhase();
    });

    // Начальное отображение: режим Work, полное время, 0 завершённых.
    updateModeDisplay(m_timer->mode());
    onTick(m_timer->remainingSeconds());
    onPomodoroCompleted(m_timer->completedPomodoros());
}

void PomodoroWidget::toggleStartPause()
{
    if (m_timer->isRunning()) {
        m_timer->pause();
        setRunningButtonsState(false);
    } else {
        m_timer->start();
        setRunningButtonsState(true);
    }
}

void PomodoroWidget::startForTask(int eventId, const QDate &occurrenceDate, const QString &taskLabel)
{
    m_linkedEventId = eventId;
    m_linkedOccurrenceDate = occurrenceDate;
    m_currentTaskLabel->setText(QString("Pomodoro: %1").arg(taskLabel));
    m_timer->startFresh();
    setRunningButtonsState(true);
}

void PomodoroWidget::showNoCurrentTask()
{
    // Ничего не трогаем в таймере/привязке - просто сообщаем пользователю,
    // что "Start Current Task" не нашёл, что запускать. Если до этого
    // таймер был привязан к какой-то задаче - привязка остаётся, только
    // текст временно меняется на пояснение (следующий тик/действие его
    // не тронет, но явный startForTask() позже - переопределит).
    m_currentTaskLabel->setText("No current task");
}

void PomodoroWidget::setRunningButtonsState(bool running)
{
    m_startButton->setEnabled(!running);
    m_pauseButton->setEnabled(running);
}

void PomodoroWidget::onTick(int remainingSeconds)
{
    // Остаток со знаком: после нуля фаза идёт в минус ("-05:00").
    m_timeLabel->setText(formatPomodoroTime(remainingSeconds));
}

void PomodoroWidget::onModeChanged(PomodoroMode mode)
{
    // Только отображение. Уведомления отсюда убраны (Stage D3a): modeChanged
    // эмитится и при "Start Pomodoro" (startFresh), и при ручном переходе -
    // это не "фаза закончилась". Для уведомлений есть phaseElapsed().
    updateModeDisplay(mode);
}

void PomodoroWidget::onPhaseElapsed(PomodoroMode finishedMode)
{
    updateNextPhaseButton(); // Work дошёл до нуля - "Take break" становится активной

    if (!m_notificationService)
        return;

    if (finishedMode == PomodoroMode::Work)
        m_notificationService->showNotification("Pomodoro finished", "Time for a break.");
    else
        m_notificationService->showNotification("Break finished", "Time to focus again.");
}

void PomodoroWidget::updateModeDisplay(PomodoroMode mode)
{
    m_modeLabel->setText(modeDisplayName(mode).toUpper());

    // Смена режима происходит только при startFresh()/startNextPhase(), и в
    // обоих случаях таймер на этот момент остановлен (startFresh после смены
    // режима сам запускает отсчёт - startForTask() затем выставит "running").
    setRunningButtonsState(false);
    updateNextPhaseButton();
}

void PomodoroWidget::updateNextPhaseButton()
{
    if (m_timer->mode() == PomodoroMode::Work) {
        m_nextPhaseButton->setText("Take break");
        m_nextPhaseButton->setEnabled(m_timer->isPhaseElapsed());
    } else {
        m_nextPhaseButton->setText("Back to work");
        m_nextPhaseButton->setEnabled(true); // перерыв можно пропустить
    }
}

void PomodoroWidget::onPomodoroCompleted(int totalCompleted)
{
    m_completedLabel->setText(QString("Completed pomodoros: %1").arg(totalCompleted));

    // Если таймер сейчас привязан к конкретному вхождению - сообщаем об
    // этом наружу, чтобы MainWindow сохранил +1 pomodoro для него в БД.
    // PomodoroTimer сам не знает про события - эту связь держит только
    // PomodoroWidget.
    if (m_linkedEventId != -1)
        emit pomodoroCompletedForEvent(m_linkedEventId, m_linkedOccurrenceDate);
}

QString PomodoroWidget::modeDisplayName(PomodoroMode mode)
{
    switch (mode) {
    case PomodoroMode::Work:
        return "Work";
    case PomodoroMode::ShortBreak:
        return "Short break";
    case PomodoroMode::LongBreak:
        return "Long break";
    }
    return QString();
}
