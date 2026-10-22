#pragma once

#include <QObject>
#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <functional>

class AppSettings;

// Режим Pomodoro-таймера: рабочий отрезок, короткий или длинный перерыв.
enum class PomodoroMode
{
    Work,
    ShortBreak,
    LongBreak
};

// Формат времени для отображения: "25:00", "00:00", а для овертайма
// (остаток отрицательный) - со знаком: "-05:00". Чистая функция, вынесена
// из виджета, чтобы тестироваться отдельно от UI (Stage D3a).
QString formatPomodoroTime(int totalSeconds);

// PomodoroTimer - вся логика отсчёта времени, без какого-либо UI.
//
// Stage D3a - модель фаз:
//  - Остаток считается по реально прошедшему времени, а не счётом тиков
//    QTimer (см. poll()): сон компьютера, зависание UI и пропущенные тики
//    не растягивают фазу.
//  - Фаза НИКОГДА не заканчивается сама. Когда остаток достигает нуля,
//    ровно ОДИН раз фиксируется завершение (для Work - +1 к счётчику и
//    pomodoroCompleted, для любой фазы - phaseElapsed), но таймер НЕ
//    останавливается и НЕ переключает режим: он продолжает идти в минус
//    (овертайм, remainingSeconds() < 0, "-05:00").
//  - На следующую фазу пользователь переходит вручную через
//    startNextPhase(); переход отсчёт не запускает - запуск это start().
//
// Три вещи разделены намеренно: (1) достижение нуля определяется по
// накопленному времени; (2) факт завершения хранится в одном флаге
// (m_zeroReached) и срабатывает один раз за фазу; (3) овертайм - только
// отображение отрицательного остатка и ничего не запускает.
//
// Длительности фаз берутся из AppSettings при начале каждой фазы (и при
// Reset), а не зашиты в код.
class PomodoroTimer : public QObject
{
    Q_OBJECT

public:
    // Источник времени в миллисекундах. Нужен для тестов (подмена часов).
    using Clock = std::function<qint64()>;

    explicit PomodoroTimer(AppSettings *settings, QObject *parent = nullptr);

    PomodoroMode mode() const { return m_mode; }

    // Остаток текущей фазы в секундах, со знаком: отрицательный = овертайм.
    // Значение на момент последнего poll() (QTimer опрашивает 4 раза в секунду).
    int remainingSeconds() const;

    int completedPomodoros() const { return m_completedPomodoros; }
    bool isRunning() const;

    // true, если текущая фаза уже дошла до нуля (завершение зафиксировано).
    bool isPhaseElapsed() const { return m_zeroReached; }

    // Принудительно переключает на свежий рабочий отрезок (Work) и сразу
    // запускает отсчёт - используется при старте Pomodoro для конкретной
    // задачи (Этап 4), независимо от того, что было "до". Счётчик
    // завершённых pomodoro не сбрасывает; завершения НЕ эмитит.
    void startFresh();

    // Ручной переход на следующую фазу. Таймер при этом останавливается и
    // отсчёт НЕ запускается (запуск - start()). Возвращает false и ничего
    // не меняет, если переход недопустим:
    //  - из Work - только после завершения рабочей фазы (isPhaseElapsed());
    //    дальше короткий перерыв, а после каждого 4-го pomodoro - длинный;
    //  - из перерыва в Work - всегда (перерыв можно пропустить).
    // Защита живёт здесь, а не только в состоянии кнопки UI.
    bool startNextPhase();

    // Подмена источников времени (тесты). wallClockMs - настенные часы
    // (идут и во время сна), monotonicClockMs - монотонные (не зависят от
    // перевода часов).
    void setClocks(Clock wallClockMs, Clock monotonicClockMs);

    // Пересчитывает остаток по прошедшему времени и фиксирует достижение
    // нуля. Вызывается QTimer'ом; публичный, чтобы тесты могли двигать
    // подменённые часы без ожидания реального времени. Без запущенного
    // таймера ничего не делает.
    void poll();

public slots:
    void start();
    void pause();

    // Начинает ТУ ЖЕ фазу заново: полная длительность, флаг завершения
    // сброшен, таймер остановлен. Режим и счётчик не трогает. Новое
    // начисление возможно только когда эта новая сессия реально дойдёт
    // до нуля (после reset() сам по себе флаг ничего не начисляет).
    void reset();

signals:
    // Остаток в секундах (со знаком), только при смене отображаемой секунды.
    void tick(int remainingSeconds);

    // Режим сменился (startFresh/startNextPhase) - для отображения. Это НЕ
    // сигнал "фаза закончилась": для уведомлений есть phaseElapsed().
    void modeChanged(PomodoroMode mode);

    // Завершён рабочий отрезок (остаток дошёл до нуля) - ровно один раз за фазу.
    void pomodoroCompleted(int totalCompleted);

    // Любая фаза дошла до нуля - ровно один раз за фазу. По нему показывается
    // уведомление. Не эмитится при startFresh/startNextPhase/reset.
    void phaseElapsed(PomodoroMode finishedMode);

private:
    int durationForMode(PomodoroMode mode) const;
    void resetPhaseState();
    void switchToMode(PomodoroMode mode);
    void emitTick(bool force);

    // Сколько pomodoro подряд нужно завершить, чтобы наступил длинный
    // перерыв - это особенность техники Pomodoro, а не то, что имеет
    // смысл делать настраиваемым (в задании такого пункта нет).
    static constexpr int kPomodorosUntilLongBreak = 4;

    AppSettings *m_settings;
    QTimer *m_timer;
    PomodoroMode m_mode = PomodoroMode::Work;
    int m_completedPomodoros = 0;

    // Состояние текущей фазы. m_consumedMs только растёт (см. poll()), поэтому
    // остаток не может увеличиться ни при каких переводах часов.
    qint64 m_phaseLengthMs = 0;
    qint64 m_consumedMs = 0;
    bool m_zeroReached = false;
    int m_lastEmittedSeconds = 0;

    Clock m_wallClock;
    Clock m_monotonicClock;
    QElapsedTimer m_monotonic;
    qint64 m_lastWallMs = 0;
    qint64 m_lastMonotonicMs = 0;
};
