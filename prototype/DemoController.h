#pragma once
#include <QObject>
#include <QDateTime>
#include <QVariantList>
#include <memory>
#include "services/EventManager.h"
#include "services/AppSettings.h"
#include "services/PomodoroTimer.h"

class DemoController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY changed)
    Q_PROPERTY(QString nextTitle READ nextTitle NOTIFY changed)
    Q_PROPERTY(int missedCount READ missedCount NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString timerText READ timerText NOTIFY timerChanged)
    Q_PROPERTY(bool timerRunning READ timerRunning NOTIFY timerChanged)
    Q_PROPERTY(bool timerElapsed READ timerElapsed NOTIFY timerChanged)
    Q_PROPERTY(QString timerMode READ timerMode NOTIFY timerChanged)
public:
    explicit DemoController(const QString &temporaryDatabasePath, QObject *parent = nullptr);
    bool initialize();
    bool smoke();
    QVariantList events() const { return m_rows; }
    QString currentTitle() const;
    QString nextTitle() const;
    int missedCount() const { return m_snapshot.missedCount; }
    QString message() const { return m_message; }
    QString timerText() const;
    bool timerRunning() const { return m_timer.isRunning(); }
    bool timerElapsed() const { return m_timer.isPhaseElapsed(); }
    QString timerMode() const;
    Q_INVOKABLE bool startEvent(int eventId, const QString &date);
    Q_INVOKABLE bool completeEvent(int eventId, const QString &date);
    Q_INVOKABLE bool reopen();
    Q_INVOKABLE void toggleTimer();
    Q_INVOKABLE void resetTimer();
    Q_INVOKABLE void nextPhase();
signals:
    void changed();
    void timerChanged();
private:
    void refresh();
    bool containsOccurrence(int eventId, const QString &date) const;
    bool result(bool ok, const QString &success);
    const QString m_path;
    const QDate m_day{2026, 12, 14};
    const QDateTime m_demoNow{m_day, QTime(10, 5)};
    std::unique_ptr<EventManager> m_db;
    AppSettings m_settings;
    PomodoroTimer m_timer;
    NowSnapshot m_snapshot;
    QVariantList m_rows;
    QString m_message;
    int m_primary = -1;
    int m_series = -1;
    int m_done = -1;
};
