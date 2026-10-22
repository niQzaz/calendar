#pragma once

#include "models/Event.h"
#include "models/Category.h"
#include "models/Execution.h"

#include <QVector>
#include <QSet>
#include <QDate>
#include <QString>

// EventManager отвечает за хранение событий в SQLite.
//
// В Этапе 1 (MVP) события хранились в QVector в оперативной памяти.
// Публичный интерфейс класса почти не изменился (addEvent/removeEvent/
// eventsForDate/datesWithEvents остались) - поменялась только реализация
// внутри .cpp. UI (MainWindow) от этого почти не пострадал - именно
// ради этого EventManager был с самого начала вынесен в отдельный
// класс, а не размазан по MainWindow.
//
// Добавились:
//  - updateEvent() - для редактирования существующего события;
//  - eventById()   - нужен диалогу редактирования, чтобы получить
//                     полные данные события по его id из списка.
class EventManager
{
public:
    // Открывает (или создаёт, если его ещё нет) файл базы данных
    // и создаёт таблицу events, если она отсутствует.
    EventManager();

    // То же самое, но с явным путём к файлу БД и именем подключения Qt SQL -
    // используется тестами (например, ":memory:" + уникальное имя на каждый
    // тест), чтобы не трогать реальную пользовательскую базу и не пересекаться
    // с другими открытыми соединениями. Обычный конструктор выше просто
    // вызывает этот с вычисленным путём по умолчанию и именем подключения
    // по умолчанию - поведение для существующих вызывающих не меняется.
    EventManager(const QString &databasePath, const QString &connectionName);

    ~EventManager();

    // EventManager владеет соединением с БД (именованным подключением
    // Qt SQL) - это ресурс, копировать его не нужно и небезопасно,
    // поэтому явно запрещаем копирование (тот же принцип, что у RAII-обёрток
    // вроде std::unique_ptr).
    EventManager(const EventManager &) = delete;
    EventManager &operator=(const EventManager &) = delete;

    // Добавляет событие, возвращает присвоенный базой id.
    // Поле event.id при этом игнорируется. При ошибке возвращает -1.
    int addEvent(const Event &event);

    // Обновляет событие с идентификатором event.id. true при успехе.
    //
    // Stage D1: возвращает false БЕЗ записи, если правка рассогласовала бы
    // дату/время события и историю его выполнения - см.
    // executionConflictsForEdit() ниже. Это защита на уровне модели, а не
    // только в UI: она действует для любого вызывающего кода.
    bool updateEvent(const Event &event);

    // Stage D1 - какие записи выполнения "осиротила" бы правка `edited`
    // (event.id определяет, какое событие правится). Возвращает даты
    // вхождений; пустой список - правка безопасна. "История" - запись со
    // СОХРАНЁННЫМ статусом Running или Completed. Ничего не пишет в БД.
    //
    //  - Одноразовое событие: конфликт, если у его даты есть история и
    //    правка меняет дату или время НАЧАЛА (либо дата перестаёт быть
    //    вхождением). Название, категория, описание, время окончания и т.д.
    //    не ограничиваются.
    //  - Серия: общей блокировки НЕТ - один выполненный день серию не
    //    замораживает. Конфликт только для дат с историей, которые сейчас
    //    являются вхождениями, а после правки перестали ими быть (сдвиг
    //    якоря на другой день недели, интервал, дата окончания, превращение
    //    серии в одноразовое событие). Время начала/окончания серии менять
    //    можно (ключ записи - дата, она не меняется); оно не версионируется
    //    и ретроактивно меняет плановое окно прошлых вхождений.
    //  - Записи с историей на датах, которые и по СОХРАНЁННОМУ правилу не
    //    являются вхождениями (старые сироты), не считаются - иначе они
    //    блокировали бы любые правки навсегда.
    QVector<QDate> executionConflictsForEdit(const Event &edited) const;

    // Удаляет событие по id. true, если событие было найдено и удалено.
    // Stage D4: удаление самого события, его execution-записей и исключений
    // повторений выполняется одной транзакцией - при ошибке любого шага
    // откат, ничего не удалено, false.
    bool removeEvent(int id);

    // Находит событие по id. Возвращает true и заполняет outEvent, если найдено.
    bool eventById(int id, Event &outEvent) const;

    // Увеличивает счётчик завершённых pomodoro для события на 1.
    //
    // Stage D3b: это УНАСЛЕДОВАННЫЙ счётчик уровня события (events.
    // pomodoros_completed, общий на все вхождения серии). Остаётся рабочим -
    // его используют базы, где ещё нет счётчика по вхождению, и существующие
    // данные. Пока UI не переключён на счётчик по вхождению (следующие шаги
    // D3b), поведение приложения прежнее.
    bool incrementPomodoroCount(int id);

    // --- Stage D3b: счётчик Pomodoro ПО ВХОЖДЕНИЮ ---
    //
    // Хранится в event_executions.pomodoros_completed по ключу (event_id,
    // occurrence_date). Доступен только если в базе есть этот столбец (новые
    // базы создают его сами; для существующих его добавит миграция в
    // следующем шаге D3b). Пока столбца нет - false, и ничего из API ниже
    // в базу не пишет: приложение продолжает работать по старому счётчику.
    bool perOccurrencePomodoroSupported() const { return m_perOccurrencePomodoro; }

    // Сколько pomodoro завершено по вхождению. 0, если записи нет или
    // столбца нет в базе.
    int pomodoroCountForOccurrence(int eventId, const QDate &occurrenceDate) const;

    // +1 к счётчику вхождения. false (и ничего не пишет), если столбца нет,
    // дата невалидна или события с таким id нет (иначе после удаления события
    // при работающем таймере осталась бы "осиротевшая" запись). Если записи
    // выполнения по вхождению ещё нет, создаётся запись со статусом Planned
    // и счётчиком 1: Planned равносилен "ничего не произошло" (см.
    // resolveExecutionStatus), поэтому эффективный статус и разрешённые
    // переходы не меняются. Существующую запись (статус, actualStart/End)
    // не трогает - меняет только счётчик.
    bool incrementPomodoroCountForOccurrence(int eventId, const QDate &occurrenceDate);

    // Все события на дату, отсортированные по времени начала.
    QVector<Event> eventsForDate(const QDate &date) const;

    // Даты в диапазоне [rangeStart, rangeEnd], на которые есть хотя бы одно
    // событие (обычное или повторяющееся). Диапазон обязателен: у повторяющегося
    // события без даты окончания "все даты, на которые оно есть" - бесконечное
    // множество, поэтому считаем только для конкретного видимого диапазона
    // (используется MonthView, чтобы пометить такие дни в сетке месяца).
    QSet<QDate> datesWithEvents(const QDate &rangeStart, const QDate &rangeEnd) const;

    // Все события (обычные и повторяющиеся) в диапазоне [rangeStart, rangeEnd],
    // каждое с полем date, выставленным в конкретную дату вхождения -
    // используется MonthView для отрисовки мини-карточек событий внутри ячеек,
    // а в будущем и Week/Day View. Та же идея, что у eventsForDate(), только
    // сразу на диапазон дат, а не на один день.
    QVector<Event> eventsInRange(const QDate &rangeStart, const QDate &rangeEnd) const;

    // --- Категории (MVP2) ---
    // Отдельная таблица categories - см. models/Category.h. Event хранит
    // только category_id (внешний ключ, без принудительного FK-контроля
    // средствами SQLite - в остальной схеме их тоже нет); имя и цвет
    // Event получает через LEFT JOIN при чтении, а не хранит у себя.

    // Добавляет категорию, возвращает присвоенный базой id. -1 при ошибке.
    int addCategory(const Category &category);

    // Обновляет категорию с идентификатором category.id. true при успехе.
    bool updateCategory(const Category &category);

    // Удаляет категорию по id. У всех событий, ссылавшихся на неё,
    // category_id сбрасывается в "без категории" (а не событие целиком) -
    // потеря цвета категории не должна тихо удалять чужие события.
    bool removeCategory(int id);

    // Находит категорию по id. Возвращает true и заполняет outCategory, если найдена.
    bool categoryById(int id, Category &outCategory) const;

    // Все категории, отсортированные по имени - для выпадающих списков в UI.
    QVector<Category> allCategories() const;

    // --- Execution (MVP 3.0, Task Execution Foundation) ---
    // Учёт фактического выполнения ОДНОГО КОНКРЕТНОГО вхождения задачи -
    // см. models/Execution.h за ExecutionStatus/EventExecution и чистыми
    // функциями расчёта (resolveExecutionStatus, *DeviationSeconds).
    // Хранится в отдельной таблице event_executions, максимум по одной
    // строке на (event_id, occurrence_date) - для разового события это
    // всегда одна и та же дата; для повторяющегося - у каждого конкретного
    // вхождения своя независимая запись, создаётся лениво (только когда
    // пользователь реально нажал Start/Complete по этому вхождению),
    // НЕ заранее на каждое будущее вхождение серии.

    // Сохранённая execution-запись для вхождения, если она есть.
    // false, если по этому вхождению ещё не было никаких действий -
    // это НЕ ошибка, эффективный статус в таком случае - Planned/Missed,
    // см. effectiveStatus() ниже.
    bool executionForOccurrence(int eventId, const QDate &occurrenceDate, EventExecution &outExecution) const;

    // Отмечает вхождение начатым: status=Running, actualStart=startedAt.
    //
    // Stage D1 - допустим только из Planned/Missed (или когда записи ещё
    // нет). Из Running (сбросил бы actualStart), Completed (вернул бы
    // завершённую задачу в Running), Postponed, Cancelled - false, и
    // существующая запись остаётся нетронутой.
    bool startOccurrence(int eventId, const QDate &occurrenceDate, const QDateTime &startedAt);

    // Отмечает вхождение завершённым: status=Completed. Если до этого было
    // startOccurrence() (actualStart уже сохранён) - фиксирует actualEnd
    // тоже ("Track actual time", раздел 4); если Complete нажали без
    // предварительного Start - actualStart/actualEnd остаются невалидными
    // ("Manual completion", раздел 4). Это не отдельная настройка - просто
    // то, нажимал ли пользователь Start до этого или нет.
    //
    // Stage D1 - допустим только из Planned/Running/Missed (или когда записи
    // ещё нет). Из Completed (сдвинул бы actualEnd), Postponed, Cancelled -
    // false, существующая запись остаётся нетронутой.
    bool completeOccurrence(int eventId, const QDate &occurrenceDate, const QDateTime &completedAt);

    // Эффективный статус вхождения ПРЯМО СЕЙЧАС - объединяет сохранённое
    // состояние (если есть) с grace period и текущим моментом через
    // resolveExecutionStatus(). НЕ пишет ничего в БД - см. calendar_project_
    // context_v1.md, раздел 6 ("не делать автоматическое изменение
    // состояния только по таймеру UI"): вызывающий код может дёргать этот
    // метод сколько угодно раз для обновления отображения, база при этом
    // не трогается.
    ExecutionStatus effectiveStatus(int eventId, const QDate &occurrenceDate,
                                     const QTime &plannedStart, const QTime &plannedEnd,
                                     const QDateTime &now,
                                     int gracePeriodMinutes = kDefaultGracePeriodMinutes) const;

    // NOW screen - собирает события дня (обычно - сегодня) вместе с
    // резолвнутым статусом каждого и самой execution-записью (та же логика,
    // что в effectiveStatus(), но выполняется инлайн, а не через него -
    // чтобы заодно вернуть и EventExecution для расчёта deviation в UI,
    // не делая по ней ещё один отдельный запрос), и определяет текущую/
    // следующую задачу через findCurrentTask()/findNextTask() (models/
    // Execution.h - там же вся логика выбора, здесь только сборка данных).
    // НЕ пишет ничего в БД - то же чтение+вычисление, что и effectiveStatus().
    NowSnapshot nowSnapshot(const QDate &date, const QDateTime &now,
                             int gracePeriodMinutes = kDefaultGracePeriodMinutes) const;

    // --- Reschedule (MVP3, Reschedule) ---
    // Переносит ОДНО конкретное вхождение на новые дату/время.
    //
    // Две принципиально разные ветки (см. models/Event.h за объяснением
    // разницы между шаблоном и вхождением):
    //
    //  - recurrenceType == None: вхождение и есть событие - переносится
    //    через обычный updateEvent() на ту же строку, тот же event.id.
    //    Новая строка/exception не создаются.
    //
    //  - recurrenceType != None: eventId - id ШАБЛОНА серии, occurrenceDate -
    //    какое конкретно вхождение переносится. Шаблон НЕ меняется вообще -
    //    вместо этого (event_id=eventId, excluded_date=occurrenceDate)
    //    добавляется в recurrence_exceptions (дальше eventsForDate()/
    //    eventsInRange() перестают генерировать это вхождение), и создаётся
    //    новая ОБЫЧНАЯ (recurrence_type='none') строка events на новые
    //    дату/время - title/description/category/priority/timezone
    //    скопированы из шаблона, pomodorosCompleted = 0 (это НЕ копия
    //    истории серии, а новое независимое событие). С этого момента
    //    перенесённое вхождение ничем не отличается от обычного разового
    //    события - Execution/Pomodoro/drag/resize работают с ним штатно,
    //    без единой правки в их коде.
    //
    // В обоих ветках разрешены только статусы Planned и Missed (через
    // effectiveStatus()) - Running/Completed отклоняются до каких-либо
    // изменений БД. outNewEventId (если не nullptr) заполняется только
    // в recurring-ветке - для one-time id события не меняется.
    // now - по умолчанию текущий момент; явный параметр, как и у effectiveStatus()/
    // nowSnapshot(), нужен для детерминированных тестов Planned/Missed/Running/
    // Completed guard'а ниже - без него поведение зависело бы от реального
    // времени на машине, где идёт тест.
    bool rescheduleOccurrence(int eventId, const QDate &occurrenceDate,
                               const QDate &newDate, const QTime &newStart, const QTime &newEnd,
                               int *outNewEventId = nullptr,
                               const QDateTime &now = QDateTime::currentDateTime());

private:
    // Загружает все события с recurrence_type != 'none' - их всегда немного
    // (это шаблоны, а не отдельные повторения), поэтому дальше с ними
    // работаем в памяти через eventOccursOnDate(), а не через SQL.
    QVector<Event> allRecurringTemplates() const;

    // Stage D3b - есть ли в event_executions столбец pomodoros_completed
    // (определяется один раз при открытии базы).
    bool m_perOccurrencePomodoro = false;

    // Записывает статус и actual_start/actual_end по (event_id, occurrence_date) -
    // общая часть startOccurrence()/completeOccurrence().
    //
    // Stage D3b: UPDATE существующей строки, а при отсутствии - INSERT.
    // Раньше было INSERT OR REPLACE: оно удаляет строку и вставляет заново,
    // поэтому любой столбец вне списка INSERT (в частности pomodoros_completed)
    // сбрасывался бы в DEFAULT при каждом Start/Complete, а id строки менялся.
    // Теперь у существующей строки меняются ТОЛЬКО status/actual_start/
    // actual_end, id и счётчик сохраняются. Работает на обеих схемах
    // (со столбцом счётчика и без него).
    bool upsertExecution(const EventExecution &execution);

    // true, если вхождение (templateEventId, date) было перенесено
    // (т.е. в recurrence_exceptions есть такая строка) - значит
    // eventsForDate()/eventsInRange() не должны генерировать его на эту
    // дату из правила повторения; false и при отсутствии записи, и при
    // ошибке запроса (безопасный дефолт - "не исключено").
    bool hasRecurrenceException(int eventId, const QDate &date) const;

    QString m_connectionName;
};
