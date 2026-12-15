#include "MainWindow.h"
#include "CalendarView.h"
#include "EventDialog.h"
#include "RescheduleDialog.h"
#include "PomodoroWidget.h"
#include "SettingsDialog.h"
#include "CategoryManagerDialog.h"
#include "services/CsvImporter.h"
#include "services/CalendarCommands.h"
#include "services/NotificationService.h"
#include "services/EventReminder.h"
#include "services/ThemeManager.h"
#include "models/Execution.h"

#include <QListWidget>
#include <QListWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QSplitter>
#include <QWidget>
#include <QMenuBar>
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QMap>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Calendar");
    resize(900, 600);

    // ThemeManager создаётся первым - его конструктор сразу применяет
    // сохранённую тему ко всему приложению (палитра + QSS), прежде чем
    // остальные виджеты этого окна будут созданы и показаны.
    m_themeManager = new ThemeManager(&m_settings, this);

    auto *fileMenu = menuBar()->addMenu("File");

    m_calendarView = new CalendarView(this);
    m_notificationService = new NotificationService(&m_settings, this);
    m_pomodoro = new PomodoroWidget(&m_settings, m_notificationService, this);
    m_eventReminder = new EventReminder(&m_eventManager, m_notificationService, this);

    m_calendarView->setFirstDayOfWeek(m_settings.sundayFirst());
    m_calendarView->setTheme(m_themeManager->currentTheme());
    connect(m_themeManager, &ThemeManager::themeChanged, m_calendarView, &CalendarView::setTheme);

    // Действия меню создаём только теперь - m_togglePomodoroAction
    // подключается напрямую к m_pomodoro, а m_goToTodayAction - к m_calendarView
    // (через лямбду), оба должны уже существовать к этому моменту.
    m_newEventAction = new QAction("New event", this);
    connect(m_newEventAction, &QAction::triggered, this, &MainWindow::onAddEventClicked);
    fileMenu->addAction(m_newEventAction);

    m_importCsvAction = new QAction("Import CSV...", this);
    connect(m_importCsvAction, &QAction::triggered, this, &MainWindow::onImportCsvClicked);
    fileMenu->addAction(m_importCsvAction);

    fileMenu->addSeparator();

    auto *settingsAction = fileMenu->addAction("Settings...");
    connect(settingsAction, &QAction::triggered, this, &MainWindow::onSettingsClicked);

    auto *categoriesAction = fileMenu->addAction("Manage categories...");
    connect(categoriesAction, &QAction::triggered, this, &MainWindow::onManageCategoriesClicked);

    // Today и Pomodoro в меню не показываем - они нужны только как
    // горячие клавиши, поэтому addAction(this), а не в меню.
    m_goToTodayAction = new QAction(this);
    connect(m_goToTodayAction, &QAction::triggered, this, [this]() { m_calendarView->goToToday(); });
    addAction(m_goToTodayAction);

    m_togglePomodoroAction = new QAction(this);
    connect(m_togglePomodoroAction, &QAction::triggered, m_pomodoro, &PomodoroWidget::toggleStartPause);
    addAction(m_togglePomodoroAction);

    applyShortcuts();

    // --- Правая панель: события выбранного дня (видна только в Month View -
    // в Week/Day события показываются прямо внутри временной сетки) ---
    m_rightPanel = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(m_rightPanel);

    m_selectedDateLabel = new QLabel(m_rightPanel);
    m_selectedDateLabel->setObjectName("selectedDateLabel");

    m_eventsList = new QListWidget(m_rightPanel);
    m_eventsList->setObjectName("eventsList");

    m_hintLabel = new QLabel("Double-click an event to edit it", m_rightPanel);
    m_hintLabel->setObjectName("hintLabel");

    m_addEventButton = new QPushButton("+ Add event", m_rightPanel);
    m_addEventButton->setObjectName("panelButton");
    m_deleteEventButton = new QPushButton("Delete event", m_rightPanel);
    m_deleteEventButton->setObjectName("panelButton");
    m_deleteEventButton->setEnabled(false);
    m_startPomodoroButton = new QPushButton("Start Pomodoro", m_rightPanel);
    m_startPomodoroButton->setObjectName("panelButton");
    m_startPomodoroButton->setEnabled(false);

    // MVP 3.0 - Task Execution Foundation (минимальный технический UI,
    // см. комментарий у объявления в MainWindow.h).
    m_startTaskButton = new QPushButton("Start", m_rightPanel);
    m_startTaskButton->setObjectName("panelButton");
    m_startTaskButton->setEnabled(false);
    m_completeTaskButton = new QPushButton("Complete", m_rightPanel);
    m_completeTaskButton->setObjectName("panelButton");
    m_completeTaskButton->setEnabled(false);
    // Stage C - открывает RescheduleDialog (см. onRescheduleClicked()).
    m_rescheduleButton = new QPushButton("Reschedule", m_rightPanel);
    m_rescheduleButton->setObjectName("panelButton");
    m_rescheduleButton->setEnabled(false);
    m_taskStatusLabel = new QLabel(m_rightPanel);
    m_taskStatusLabel->setObjectName("hintLabel");

    rightLayout->addWidget(m_selectedDateLabel);
    rightLayout->addWidget(m_eventsList, 1);
    rightLayout->addWidget(m_hintLabel);
    rightLayout->addWidget(m_addEventButton);
    rightLayout->addWidget(m_deleteEventButton);
    rightLayout->addWidget(m_startPomodoroButton);
    rightLayout->addWidget(m_startTaskButton);
    rightLayout->addWidget(m_completeTaskButton);
    rightLayout->addWidget(m_rescheduleButton);
    rightLayout->addWidget(m_taskStatusLabel);
    // Stage B.1 - в Week/Day список скрыт (у него stretch 1), и без этого
    // распорки кнопки растянулись бы по всей высоте панели. Распорка с
    // stretch 0 места не забирает, пока видим список (Month).
    rightLayout->addStretch();

    auto *splitter = new QSplitter(this);
    splitter->addWidget(m_calendarView);
    splitter->addWidget(m_rightPanel);
    splitter->addWidget(m_pomodoro);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 1);
    splitter->setHandleWidth(1);

    // Небольшие отступы вокруг всего контента вместо того, чтобы сплиттер
    // упирался прямо в края окна - чуть более "продуманный" вид, чем голый
    // central widget без полей.
    auto *centralContainer = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(centralContainer);
    centralLayout->setContentsMargins(12, 12, 12, 12);
    centralLayout->addWidget(splitter);
    setCentralWidget(centralContainer);

    connect(m_calendarView, &CalendarView::dateSelected, this, &MainWindow::onDateSelected);
    connect(m_addEventButton, &QPushButton::clicked, this, &MainWindow::onAddEventClicked);
    connect(m_deleteEventButton, &QPushButton::clicked, this, &MainWindow::onDeleteEventClicked);
    connect(m_eventsList, &QListWidget::itemSelectionChanged, this, &MainWindow::onEventSelectionChanged);
    connect(m_eventsList, &QListWidget::itemDoubleClicked, this, &MainWindow::onEventDoubleClicked);
    connect(m_startPomodoroButton, &QPushButton::clicked, this, &MainWindow::onStartPomodoroClicked);
    connect(m_startTaskButton, &QPushButton::clicked, this, &MainWindow::onStartTaskClicked);
    connect(m_completeTaskButton, &QPushButton::clicked, this, &MainWindow::onCompleteTaskClicked);
    connect(m_rescheduleButton, &QPushButton::clicked, this, &MainWindow::onRescheduleClicked);
    connect(m_pomodoro, &PomodoroWidget::pomodoroCompletedForEvent, this, &MainWindow::onPomodoroCompletedForEvent);
    connect(m_pomodoro, &PomodoroWidget::startCurrentTaskRequested, this, &MainWindow::onStartCurrentTaskClicked);
    connect(m_calendarView, &CalendarView::visibleRangeChanged, this, &MainWindow::onVisibleRangeChanged);
    connect(m_calendarView, &CalendarView::createEventRequested, this, &MainWindow::onCreateEventRequested);
    connect(m_calendarView, &CalendarView::createEventRequestedWithTime, this, &MainWindow::onCreateEventRequestedWithTime);
    connect(m_calendarView, &CalendarView::editEventRequested, this, &MainWindow::onEditEventRequested);
    connect(m_calendarView, &CalendarView::eventRescheduled, this, &MainWindow::onEventRescheduled);
    connect(m_calendarView, &CalendarView::viewModeChanged, this, &MainWindow::onCalendarViewModeChanged);
    connect(m_calendarView, &CalendarView::eventSelected, this, &MainWindow::onEventSelected);
    connect(m_calendarView, &CalendarView::eventSelectionCleared, this, &MainWindow::onEventSelectionCleared);

    // Инициализируем правую панель для дня, который CalendarView
    // выбрал по умолчанию (сегодня), и сразу подсвечиваем в сетке дни,
    // на которые уже есть события, загруженные из БД с прошлого запуска.
    m_visibleRangeStart = m_calendarView->monthVisibleRangeStart();
    m_visibleRangeEnd = m_calendarView->monthVisibleRangeEnd();
    onDateSelected(m_calendarView->selectedDate());
    refreshCalendarMarkers();

    // NOW screen - onDateSelected() выше уже вызвал refreshEventsList(),
    // который вызывает refreshNowView() (см. её реализацию), так что
    // первый снимок уже готов. Таймер нужен только для случаев, когда
    // пользователь просто сидит на экране и ничего не делает - иначе
    // Missed "проявится" в NOW только при следующем действии в приложении.
    // Раз в минуту достаточно: сама задача не мутирует БД, это чтение +
    // вычисление (см. комментарий у EventManager::nowSnapshot()).
    m_nowRefreshTimer = new QTimer(this);
    m_nowRefreshTimer->setInterval(60000);
    connect(m_nowRefreshTimer, &QTimer::timeout, this, &MainWindow::refreshNowView);
    m_nowRefreshTimer->start();
}

void MainWindow::onDateSelected(const QDate &date)
{
    m_selectedDateLabel->setText(date.toString("dddd, d MMMM yyyy"));
    refreshEventsList();
}

void MainWindow::refreshEventsList()
{
    m_eventsList->clear();

    const QDate date = m_calendarView->selectedDate();
    const QVector<Event> events = m_eventManager.eventsForDate(date);
    const QDateTime now = QDateTime::currentDateTime();

    for (const Event &event : events) {
        QString text = QString("%1 - %2   %3")
            .arg(event.startTime.toString("HH:mm"))
            .arg(event.endTime.toString("HH:mm"))
            .arg(event.title);

        if (event.pomodorosCompleted > 0)
            text += QString("   \xF0\x9F\x8D\x85\xC3\x97%1").arg(event.pomodorosCompleted);

        const QString recurrence = recurrenceSummary(event);
        if (!recurrence.isEmpty())
            text += QString("   \xE2\x86\xBB %1").arg(recurrence); // ↻ значок повтора

        // MVP 3.0 - execution status. Ничего не пишет в БД - effectiveStatus()
        // только читает сохранённое состояние (если есть) и текущее время.
        // Planned - самый частый случай (ничего ещё не произошло), поэтому
        // для него бейдж не показываем - не загромождать список пометкой
        // "и так понятного по умолчанию" состояния.
        const ExecutionStatus status = m_eventManager.effectiveStatus(
            event.id, event.date, event.startTime, event.endTime, now);
        switch (status) {
        case ExecutionStatus::Running:   text += "   \xE2\x8F\xB1 Running"; break;   // ⏱
        case ExecutionStatus::Completed: text += "   \xE2\x9C\x93 Done"; break;      // ✓
        case ExecutionStatus::Missed:    text += "   \xE2\x9A\xA0 Missed"; break;    // ⚠
        case ExecutionStatus::Postponed: text += "   \xE2\x86\xAA Postponed"; break; // ↪ (не выставляется UI пока - раздел 8)
        case ExecutionStatus::Cancelled: text += "   \xE2\x9C\x97 Cancelled"; break;  // ✗ (не выставляется UI пока)
        case ExecutionStatus::Planned:   break;
        }

        auto *item = new QListWidgetItem(text, m_eventsList);
        item->setData(Qt::UserRole, event.id);
        if (!event.description.isEmpty())
            item->setToolTip(event.description);
    }

    // Month (и Now, где панель скрыта): как и раньше - список перестроен
    // заново (новые QListWidgetItem), прежнее выделение больше не на что
    // указывать, поэтому общий контекст выбора сбрасывается.
    //
    // Week/Day (Stage B.1): источник выбора - блок в сетке, который этим
    // обновлением не перестраивается как "выбранный" (подсветка в TimeGridView
    // держится по (id, дата)). Поэтому выбор СОХРАНЯЕМ - иначе после Start
    // кнопки гасли бы и статус пропадал, хотя блок остаётся подсвеченным.
    // Сбрасываем только если выбранное вхождение исчезло (удалено, перенесено,
    // сменило дату) - и тогда же снимаем подсветку в сетке.
    const CalendarViewMode mode = m_calendarView->viewMode();
    const bool gridMode = (mode == CalendarViewMode::Week || mode == CalendarViewMode::Day);

    if (gridMode && selectionStillValid()) {
        // выбор остаётся - ниже только пересчёт кнопок/статуса
    } else {
        m_selectedEventId = -1;
        m_selectedOccurrenceDate = QDate();
        if (gridMode)
            m_calendarView->clearGridSelection();
    }
    updateTaskActionButtons();

    refreshNowView();
}

void MainWindow::refreshCalendarMarkers()
{
    if (!m_visibleRangeStart.isValid() || !m_visibleRangeEnd.isValid())
        return;

    const QVector<Event> events = m_eventManager.eventsInRange(m_visibleRangeStart, m_visibleRangeEnd);

    QMap<QDate, QVector<Event>> eventsByDate;
    for (const Event &event : events)
        eventsByDate[event.date].append(event);

    m_calendarView->setEventsForVisibleRange(eventsByDate);
}

void MainWindow::refreshNowView()
{
    const QDateTime now = QDateTime::currentDateTime();
    const NowSnapshot snapshot = CalendarCommands(m_eventManager).now(now.date(), now);
    m_calendarView->setNowSnapshot(snapshot, now);
}

void MainWindow::onVisibleRangeChanged(const QDate &start, const QDate &end)
{
    m_visibleRangeStart = start;
    m_visibleRangeEnd = end;

    // Stage B.1 - в Week/Day выбор живёт в сетке; если пользователь
    // перелистнул неделю/день, и выбранное вхождение ушло из видимого
    // диапазона, кнопки не должны продолжать действовать над ним.
    const CalendarViewMode mode = m_calendarView->viewMode();
    if ((mode == CalendarViewMode::Week || mode == CalendarViewMode::Day)
        && m_selectedOccurrenceDate.isValid()
        && (m_selectedOccurrenceDate < start || m_selectedOccurrenceDate > end)) {
        m_selectedEventId = -1;
        m_selectedOccurrenceDate = QDate();
        m_calendarView->clearGridSelection();
        updateTaskActionButtons();
    }

    refreshCalendarMarkers();
}

void MainWindow::onCalendarViewModeChanged(CalendarViewMode mode)
{
    // Stage B: панель действий теперь нужна и в Week/Day (не только
    // в Month, как было раньше) - кнопки действий (Start/Complete/Reschedule/
    // Delete/Pomodoro) и статус-лейбл нужны во всех трёх. Скрываем панель
    // только в Now - у неё свой отдельный экран. Pomodoro-панель (отдельный
    // виджет сплиттера) не трогаем - как и раньше.
    m_rightPanel->setVisible(mode != CalendarViewMode::Now);

    // Stage B.1 - список событий, заголовок с датой, подсказка и "+ Add event"
    // привязаны к выбранной дате MonthView, поэтому имеют смысл только в Month.
    // В Week/Day события видны прямо в сетке (создание - кликом по сетке или
    // через File > New event), а список показывал бы события другого дня и
    // перезаписывал бы выбор, сделанный в сетке.
    const bool isMonth = (mode == CalendarViewMode::Month);
    m_selectedDateLabel->setVisible(isMonth);
    m_eventsList->setVisible(isMonth);
    m_hintLabel->setVisible(isMonth);
    m_addEventButton->setVisible(isMonth);

    // Переключение режима обесценивает предыдущее выделение - иначе
    // кнопки продолжали бы действовать над occurrence из уже покинутого
    // режима (выбор в Week "пережил" бы переход в Day, и наоборот).
    m_selectedEventId = -1;
    m_selectedOccurrenceDate = QDate();
    m_eventsList->clearSelection();
    m_calendarView->clearGridSelection(); // Stage B.1 - подсветка в сетке не должна пережить сброс
    updateTaskActionButtons();
}

void MainWindow::onAddEventClicked()
{
    openNewEventDialog(m_calendarView->selectedDate());
}

void MainWindow::openNewEventDialog(const QDate &defaultDate)
{
    EventDialog dialog(defaultDate, this);
    dialog.setCategories(m_eventManager.allCategories());
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (m_eventManager.addEvent(dialog.toEvent()) <= 0) {
        QMessageBox::warning(this, "New event", "Couldn't save this event.");
        return;
    }
    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::openNewEventDialog(const QDate &defaultDate, const QTime &defaultStartTime)
{
    EventDialog dialog(defaultDate, defaultStartTime, this);
    dialog.setCategories(m_eventManager.allCategories());
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (m_eventManager.addEvent(dialog.toEvent()) <= 0) {
        QMessageBox::warning(this, "New event", "Couldn't save this event.");
        return;
    }
    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::onEventSelectionChanged()
{
    // Stage B.1 - список m_eventsList осмыслен только в Month. В Week/Day он
    // скрыт, но refreshEventsList() всё равно перестраивает его (clear()
    // эмитит itemSelectionChanged) - без этой проверки такой сигнал затирал
    // бы выбор, сделанный в сетке.
    if (m_calendarView->viewMode() != CalendarViewMode::Month)
        return;

    // Month: источник выбора - клик в m_eventsList. Список всегда наполнен
    // для одной конкретной даты (см. refreshEventsList()), и в Month-режиме
    // m_calendarView->selectedDate() как раз и есть эта дата - в отличие
    // от Week/Day, где этот же вызов вернул бы дату MonthView, а не того,
    // что реально выбрано (см. Inspect-отчёт Stage B).
    QListWidgetItem *item = m_eventsList->currentItem();
    if (item) {
        m_selectedEventId = item->data(Qt::UserRole).toInt();
        m_selectedOccurrenceDate = m_calendarView->selectedDate();
    } else {
        m_selectedEventId = -1;
        m_selectedOccurrenceDate = QDate();
    }

    updateTaskActionButtons();
}

void MainWindow::onEventSelected(int eventId, const QDate &occurrenceDate)
{
    // Week/Day: источник выбора - клик по блоку события в TimeGridView,
    // пришедший через CalendarView::eventSelected. occurrenceDate здесь
    // уже корректна для конкретного вхождения (см. комментарий к сигналу
    // в TimeGridView.h) - вычислять её отдельно не нужно, в отличие от
    // Month-пути выше.
    m_selectedEventId = eventId;
    m_selectedOccurrenceDate = occurrenceDate;

    updateTaskActionButtons();
}

void MainWindow::onEventSelectionCleared()
{
    // Подсветка в сетке уже снята самим TimeGridView - здесь только общий
    // контекст выбора и состояние кнопок.
    m_selectedEventId = -1;
    m_selectedOccurrenceDate = QDate();
    updateTaskActionButtons();
}

bool MainWindow::selectionStillValid() const
{
    if (m_selectedEventId < 0 || !m_selectedOccurrenceDate.isValid())
        return false;

    const QVector<Event> events = m_eventManager.eventsForDate(m_selectedOccurrenceDate);
    for (const Event &event : events) {
        if (event.id == m_selectedEventId)
            return true;
    }
    return false;
}

void MainWindow::updateTaskActionButtons()
{
    const bool hasSelection = m_selectedEventId >= 0 && m_selectedOccurrenceDate.isValid();
    m_deleteEventButton->setEnabled(hasSelection);

    if (!hasSelection) {
        m_startPomodoroButton->setEnabled(false);
        m_startTaskButton->setEnabled(false);
        m_completeTaskButton->setEnabled(false);
        m_rescheduleButton->setEnabled(false);
        m_taskStatusLabel->clear();
        return;
    }

    Event event;
    if (!m_eventManager.eventById(m_selectedEventId, event)) {
        m_startPomodoroButton->setEnabled(false);
        m_startTaskButton->setEnabled(false);
        m_completeTaskButton->setEnabled(false);
        m_rescheduleButton->setEnabled(false);
        m_taskStatusLabel->clear();
        return;
    }

    const QDateTime now = QDateTime::currentDateTime();
    const ExecutionStatus status = m_eventManager.effectiveStatus(
        event.id, m_selectedOccurrenceDate, event.startTime, event.endTime, now);

    // Stage D1: Pomodoro запускает задачу, поэтому доступен только там, где
    // доступен и сам Start (Planned/Missed) либо задача уже идёт (Running).
    // Для Completed он раньше был включён и возвращал завершённую задачу в
    // Running. Защита есть и в EventManager - это лишь отражение в UI.
    m_startPomodoroButton->setEnabled(
        status == ExecutionStatus::Planned || status == ExecutionStatus::Running || status == ExecutionStatus::Missed);

    // Start доступен, пока ничего не завершено/не отменено/не перенесено -
    // включая Missed (реально сделать позже пропущенного окна - нормальный
    // сценарий, "лучше поздно, чем никогда"), но не повторно для Running.
    m_startTaskButton->setEnabled(status == ExecutionStatus::Planned || status == ExecutionStatus::Missed);
    // Complete доступен из Planned/Running/Missed - оба пути раздела 4
    // (с предварительным Start и без).
    m_completeTaskButton->setEnabled(
        status == ExecutionStatus::Planned || status == ExecutionStatus::Running || status == ExecutionStatus::Missed);
    // То же условие, что у Start - ровно то, что уже разрешает
    // EventManager::rescheduleOccurrence() (Running/Completed отклоняются
    // там же, на уровне backend, это просто отражение того же правила в UI).
    m_rescheduleButton->setEnabled(status == ExecutionStatus::Planned || status == ExecutionStatus::Missed);

    switch (status) {
    case ExecutionStatus::Planned:
        m_taskStatusLabel->setText("Not started yet");
        break;
    case ExecutionStatus::Running: {
        EventExecution execution;
        QString since;
        if (m_eventManager.executionForOccurrence(event.id, m_selectedOccurrenceDate, execution) && execution.actualStart.isValid())
            since = QString(" (since %1)").arg(execution.actualStart.toString("HH:mm"));
        m_taskStatusLabel->setText("Running" + since);
        break;
    }
    case ExecutionStatus::Completed:
        m_taskStatusLabel->setText("Completed");
        break;
    case ExecutionStatus::Missed:
        m_taskStatusLabel->setText("Missed");
        break;
    case ExecutionStatus::Postponed:
        m_taskStatusLabel->setText("Postponed");
        break;
    case ExecutionStatus::Cancelled:
        m_taskStatusLabel->setText("Cancelled");
        break;
    }
}

void MainWindow::onRescheduleClicked()
{
    // Stage C. Все правила (какие статусы можно переносить, как переносить
    // повторяющееся вхождение) живут в EventManager::rescheduleOccurrence() -
    // здесь только выбор нового слота и обновление интерфейса.
    if (m_selectedEventId < 0 || !m_selectedOccurrenceDate.isValid())
        return;

    Event event;
    if (!m_eventManager.eventById(m_selectedEventId, event)) {
        // событие успели удалить - просто приводим панель в порядок
        refreshEventsList();
        return;
    }

    // Один и тот же now - и для проверки статуса, и для диалога, и для
    // backend: иначе граница Planned/Missed могла бы "поплыть" между шагами.
    const QDateTime now = QDateTime::currentDateTime();

    // Состояние кнопки могло устареть (панель обновляется не по таймеру):
    // повторно проверяем то же правило, что и в updateTaskActionButtons().
    const ExecutionStatus status = m_eventManager.effectiveStatus(
        event.id, m_selectedOccurrenceDate, event.startTime, event.endTime, now);
    if (status != ExecutionStatus::Planned && status != ExecutionStatus::Missed) {
        QMessageBox::information(this, "Reschedule",
                                 "This task can no longer be rescheduled - its status has changed.");
        updateTaskActionButtons();
        return;
    }

    // Для повторяющегося события startTime/endTime шаблона - это время и у
    // выбранного вхождения (у всех вхождений серии оно одинаково).
    RescheduleDialog dialog(event.title, m_selectedOccurrenceDate, event.startTime, event.endTime, now, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (!m_eventManager.rescheduleOccurrence(
            m_selectedEventId, m_selectedOccurrenceDate,
            dialog.newDate(), dialog.newStart(), dialog.newEnd(), nullptr, now)) {
        // backend возвращает только bool, без причины - формулировка общая.
        QMessageBox::warning(this, "Reschedule",
                             "Couldn't reschedule this task. It may have been started, completed, "
                             "moved or deleted in the meantime.");
        refreshEventsList();
        refreshCalendarMarkers();
        return;
    }

    // Старое вхождение исчезло с прежней даты, новое появилось на новой -
    // перерисовываем список/маркеры/сетку/NOW тем же путём, что и drag.
    // Выбор при этом сбросится сам: Month сбрасывает его всегда, а Week/Day -
    // потому что selectionStillValid() больше не находит вхождение на старой дате.
    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::onEventDoubleClicked(QListWidgetItem *item)
{
    openEditEventDialog(item->data(Qt::UserRole).toInt());
}

void MainWindow::openEditEventDialog(int eventId)
{
    Event existingEvent;
    if (!m_eventManager.eventById(eventId, existingEvent))
        return;

    EventDialog dialog(existingEvent, this);
    dialog.setCategories(m_eventManager.allCategories());
    if (dialog.exec() != QDialog::Accepted)
        return;

    Event edited = dialog.toEvent();

    // Stage D1: правка не должна рассогласовать расписание и историю
    // выполнения. Если она это сделает, откатываем только "ломающие" поля к
    // сохранённым значениям, остальное (название, категория и т.д.)
    // сохраняем и сообщаем пользователю, что именно не применилось.
    QVector<QDate> conflicts = m_eventManager.executionConflictsForEdit(edited);
    if (!conflicts.isEmpty()) {
        const bool oneTime = (existingEvent.recurrenceType == RecurrenceType::None);

        // Серия: возвращаем дату (якорь) и правило повторения. Время
        // начала/окончания серии меняется свободно.
        // Одноразовое: возвращаем дату и весь временной блок (иначе
        // сдвинутое начало с новым концом дало бы неожиданную длительность).
        if (oneTime) {
            // Блок времени возвращаем только если его реально сдвинули
            // (дата/начало); правка одного лишь конца сама по себе не
            // конфликтует и сохраняется.
            if (edited.date != existingEvent.date || edited.startTime != existingEvent.startTime) {
                edited.date = existingEvent.date;
                edited.startTime = existingEvent.startTime;
                edited.endTime = existingEvent.endTime;
            }
        } else {
            edited.date = existingEvent.date;
            edited.recurrenceType = existingEvent.recurrenceType;
            edited.recurrenceInterval = existingEvent.recurrenceInterval;
            edited.recurrenceEndDate = existingEvent.recurrenceEndDate;
        }

        // Одноразовое событие могло конфликтовать и из-за правила повторения
        // (дата перестала быть вхождением) - тогда откатываем и его.
        if (!m_eventManager.executionConflictsForEdit(edited).isEmpty()) {
            edited.recurrenceType = existingEvent.recurrenceType;
            edited.recurrenceInterval = existingEvent.recurrenceInterval;
            edited.recurrenceEndDate = existingEvent.recurrenceEndDate;
        }

        QStringList shownDates;
        for (int i = 0; i < conflicts.size() && i < 3; ++i)
            shownDates << conflicts[i].toString("dd.MM.yyyy");
        QString datesText = shownDates.join(", ");
        if (conflicts.size() > 3)
            datesText += ", ...";

        const QString message = oneTime
            ? QString("The date and start time of a running or completed task can't be changed. "
                      "Your other changes were saved.")
            : QString("The date and repeat schedule of this series can't be changed this way: it would "
                      "detach occurrences that are already running or completed (%1). "
                      "Your other changes were saved.").arg(datesText);
        QMessageBox::information(this, "Some changes weren't applied", message);
    }

    if (!m_eventManager.updateEvent(edited)) {
        // Страховка: защита в модели не пропустила правку (или ошибка БД).
        QMessageBox::warning(this, "Edit event", "Couldn't save the changes to this event.");
    }
    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::onCreateEventRequested(const QDate &date)
{
    openNewEventDialog(date);
}

void MainWindow::onCreateEventRequestedWithTime(const QDate &date, const QTime &time)
{
    openNewEventDialog(date, time);
}

void MainWindow::onEditEventRequested(int eventId)
{
    openEditEventDialog(eventId);
}

void MainWindow::onEventRescheduled(int eventId, const QDate &newDate, const QTime &newStartTime, const QTime &newEndTime)
{
    // TimeGridView уже отфильтровал повторяющиеся события сам (не начинает
    // для них drag), так что eventById() здесь всегда должен найти именно
    // ту единственную запись в БД, которую и нужно подвинуть - не шаблон
    // серии и не какое-то отдельное "вхождение".
    Event event;
    if (!m_eventManager.eventById(eventId, event))
        return; // событие успели удалить, пока тащили - просто ничего не делаем

    // Stage C - обычное обновление записи не знает про статусы выполнения, и
    // без этой проверки выполняющуюся/завершённую задачу можно было бы
    // утащить на другое время в обход запрета rescheduleOccurrence().
    // Блокируем только изменение даты/начала, т.е. именно перенос; растяжение
    // конца (дату и начало не меняет) остаётся разрешённым. Сетка вернёт блок
    // на место сама: превью перетаскивания рисуется из её данных, а не из БД.
    const bool startMoved = (newDate != event.date || newStartTime != event.startTime);
    if (startMoved) {
        const ExecutionStatus status = m_eventManager.effectiveStatus(
            event.id, event.date, event.startTime, event.endTime, QDateTime::currentDateTime());
        if (status == ExecutionStatus::Running || status == ExecutionStatus::Completed) {
            QMessageBox::information(
                this, "Can't move task",
                "A running or completed task can't be moved. You can still adjust its end time.");
            return;
        }
    }

    event.date = newDate;
    event.startTime = newStartTime;
    event.endTime = newEndTime;

    if (!m_eventManager.updateEvent(event))
        return;

    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::onStartPomodoroClicked()
{
    if (m_selectedEventId < 0 || !m_selectedOccurrenceDate.isValid())
        return;

    Event event;
    if (!m_eventManager.eventById(m_selectedEventId, event))
        return;

    startPomodoroForOccurrence(event, m_selectedOccurrenceDate);
}

void MainWindow::onStartCurrentTaskClicked()
{
    const QDateTime now = QDateTime::currentDateTime();
    const NowSnapshot snapshot = CalendarCommands(m_eventManager).now(now.date(), now);

    if (!snapshot.hasCurrent) {
        m_pomodoro->showNoCurrentTask();
        return;
    }

    // snapshot.current.event.date - уже дата КОНКРЕТНОГО вхождения (для
    // повторяющегося события - именно та, на которую его развернул
    // eventsForDate() внутри nowSnapshot(), не дата якоря серии), так что
    // отдельно её вычислять не нужно, в отличие от onStartPomodoroClicked() выше.
    startPomodoroForOccurrence(snapshot.current.event, snapshot.current.event.date);
}

void MainWindow::startPomodoroForOccurrence(const Event &event, const QDate &occurrenceDate)
{
    const QDateTime now = QDateTime::currentDateTime();
    const ExecutionStatus status = m_eventManager.effectiveStatus(
        event.id, occurrenceDate, event.startTime, event.endTime, now);

    // Если уже Running - НЕ зовём startOccurrence() повторно: это
    // перезаписало бы actual_start на текущий момент, хотя задача по факту
    // уже началась раньше. Pomodoro же всё равно (пере)запускаем - это его
    // обычная, не меняющаяся семантика повторного Start.
    // Stage D1: для уже завершённой/закрытой задачи Pomodoro не запускаем -
    // иначе startOccurrence() вернул бы её в Running и стёр завершение.
    if (status == ExecutionStatus::Completed
        || status == ExecutionStatus::Postponed
        || status == ExecutionStatus::Cancelled) {
        QMessageBox::information(this, "Pomodoro",
                                 "This task is already completed or closed, so a Pomodoro can't be started for it.");
        return;
    }

    if (status != ExecutionStatus::Running) {
        // Модель тоже защищена (D1): если состояние успело измениться, Start
        // вернёт false - тогда таймер не запускаем, чтобы он не работал над
        // задачей, которая не перешла в Running.
        if (CalendarCommands(m_eventManager).start({event.id, occurrenceDate}, now) != CommandResult::Success) {
            QMessageBox::warning(this, "Pomodoro",
                                 "Couldn't start this task - its status has changed.");
            refreshEventsList();
            return;
        }
    }

    const QString taskLabel = QString("%1 (%2\xE2\x80\x93%3)")
        .arg(event.title, event.startTime.toString("HH:mm"), event.endTime.toString("HH:mm"));
    m_pomodoro->startForTask(event.id, occurrenceDate, taskLabel);

    refreshEventsList(); // подхватит новый статус (бейдж в списке, NOW - через refreshNowView() внутри)
}

void MainWindow::onPomodoroCompletedForEvent(int eventId, const QDate &occurrenceDate)
{
    // occurrenceDate пока не используется для хранения (incrementPomodoroCount
    // остаётся прежним, не occurrence-aware счётчиком - см. отчёт анализа:
    // полноценная occurrence-aware pomodoro-статистика - отдельная задача,
    // не в этом scope). Параметр уже протащен через сигнал, чтобы эта
    // функция была готова использовать его, когда такая статистика появится,
    // без необходимости снова менять сигнатуру сигнала.
    Q_UNUSED(occurrenceDate);
    m_eventManager.incrementPomodoroCount(eventId);
    refreshEventsList();
}

void MainWindow::onStartTaskClicked()
{
    if (m_selectedEventId < 0 || !m_selectedOccurrenceDate.isValid())
        return;

    CalendarCommands(m_eventManager).start({m_selectedEventId, m_selectedOccurrenceDate}, QDateTime::currentDateTime());
    refreshEventsList();
}

void MainWindow::onCompleteTaskClicked()
{
    if (m_selectedEventId < 0 || !m_selectedOccurrenceDate.isValid())
        return;

    CalendarCommands(m_eventManager).complete({m_selectedEventId, m_selectedOccurrenceDate}, QDateTime::currentDateTime());
    refreshEventsList();
}

void MainWindow::onImportCsvClicked()
{
    const QString filePath = QFileDialog::getOpenFileName(
        this, "Import schedule from CSV", QString(), "CSV files (*.csv);;All files (*)"
    );

    if (filePath.isEmpty())
        return; // пользователь отменил выбор файла

    const CsvImportResult result = CsvImporter::importFromFile(filePath);

    if (result.fileOpenFailed) {
        QMessageBox::warning(this, "Import failed", "Could not open the selected file.");
        return;
    }

    if (result.unsupportedFormat) {
        QMessageBox::warning(
            this, "Import failed",
            "This file's column headers don't match a supported format.\n\n"
            "Supported formats:\n"
            "- date,start,end,subject,description\n"
            "- TYPE,CONTENT,DESCRIPTION,PRIORITY,INDENT,DATE,DATE_LANG,TIMEZONE,DURATION,DURATION_UNIT"
        );
        return;
    }

    if (result.totalDataRows == 0) {
        QMessageBox::information(this, "Import CSV", "No data rows found in the file.");
        return;
    }

    QString summary = QString("Found %1 valid event(s) out of %2 data row(s).")
        .arg(result.validEvents.size())
        .arg(result.totalDataRows);

    if (!result.errors.isEmpty()) {
        const int maxErrorsShown = 10;
        summary += QString("\n\n%1 row(s) skipped due to errors:\n").arg(result.errors.size());
        for (int i = 0; i < qMin(maxErrorsShown, result.errors.size()); ++i)
            summary += "\n- " + result.errors[i];
        if (result.errors.size() > maxErrorsShown)
            summary += QString("\n... and %1 more").arg(result.errors.size() - maxErrorsShown);
    }

    if (result.validEvents.isEmpty()) {
        QMessageBox::warning(this, "Import CSV", summary);
        return;
    }

    summary += "\n\nImport these events?";
    const auto answer = QMessageBox::question(
        this, "Import CSV", summary, QMessageBox::Yes | QMessageBox::No
    );

    if (answer != QMessageBox::Yes)
        return;

    qsizetype imported = 0;
    for (const Event &event : result.validEvents) {
        if (m_eventManager.addEvent(event) > 0)
            ++imported;
    }

    refreshEventsList();
    refreshCalendarMarkers();

    if (imported != result.validEvents.size()) {
        QMessageBox::warning(this, "Import CSV",
            QString("Imported %1 event(s); %2 could not be saved.")
                .arg(imported).arg(result.validEvents.size() - imported));
    } else {
        QMessageBox::information(this, "Import CSV",
            QString("Imported %1 event(s).").arg(imported));
    }
}

void MainWindow::applyShortcuts()
{
    m_newEventAction->setShortcut(m_settings.shortcut(ShortcutAction::NewEvent));
    m_importCsvAction->setShortcut(m_settings.shortcut(ShortcutAction::ImportCsv));
    m_goToTodayAction->setShortcut(m_settings.shortcut(ShortcutAction::GoToToday));
    m_togglePomodoroAction->setShortcut(m_settings.shortcut(ShortcutAction::TogglePomodoro));
}

void MainWindow::onSettingsClicked()
{
    SettingsDialog dialog(&m_settings, m_themeManager, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    // Тема уже применена живьём самим ThemeManager (внутри SettingsDialog::onAccept).
    // Здесь применяем то, что ThemeManager не касается.
    m_calendarView->setFirstDayOfWeek(m_settings.sundayFirst());
    applyShortcuts();
}

void MainWindow::onManageCategoriesClicked()
{
    CategoryManagerDialog dialog(&m_eventManager, this);
    dialog.exec(); // CategoryManagerDialog пишет в EventManager сразу по каждому действию

    // Цвет/имя категории у уже загруженных Event - "снимок" на момент чтения
    // из БД (JOIN, не живая ссылка), поэтому после закрытия диалога нужно
    // перечитать события, иначе на экране останутся старые цвета/имена.
    refreshEventsList();
    refreshCalendarMarkers();
}

void MainWindow::onDeleteEventClicked()
{
    if (m_selectedEventId < 0)
        return;

    const int eventId = m_selectedEventId;

    // Повторяющееся событие в БД - одна строка-шаблон (см. Этап 6),
    // поэтому удаление затрагивает всю серию, а не только показанное
    // повторение. Предупреждаем об этом явно, прежде чем удалять.
    Event event;
    if (m_eventManager.eventById(eventId, event) && event.recurrenceType != RecurrenceType::None) {
        const auto answer = QMessageBox::question(
            this, "Delete repeating event",
            "This is a repeating event. Deleting it removes the whole series "
            "(all past and future occurrences), not just this one. Continue?",
            QMessageBox::Yes | QMessageBox::No
        );
        if (answer != QMessageBox::Yes)
            return;
    }

    m_eventManager.removeEvent(eventId);

    refreshEventsList();
    refreshCalendarMarkers();
}
