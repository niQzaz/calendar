# Архитектура: фактическое состояние и направление
Исходный SHA ae2b85b84bdfc9dfefc532853d5be7854d4aa2bd. Факты — по CMake, моделям, заголовкам и ключевым реализациям; динамическое поведение ещё не проверено.

## Текущая карта
CMake >=3.16, C++17, AUTOMOC/AUTORCC/AUTOUIC. Один executable QtCalendarApp: Qt6::Widgets + Qt6::Sql. Qt Test опционален при конфигурации. Тесты повторно компилируют исходники вместо общей библиотеки. main.cpp создаёт QApplication и MainWindow.
| Компонент (src/) | Ответственность | Повторное использование |
|---|---|---|
| models/Event.h/.cpp | Event, RecurrenceType, генерация вхождений, summary | высокое, Qt Core |
| models/Category.h | Категория | высокое |
| models/Execution.h/.cpp | Статусы, EventExecution, NowSnapshot, current/next, отклонения | высокое, Qt Core |
| services/EventManager.h/.cpp | CRUD, SQL, повторы, исключения, статусы, переносы, счётчики | высокое, Core/Sql; разделить постепенно |
| services/CsvImporter.h/.cpp | Парсинг CSV, форматы простой/недельный, кодировки, ошибки | высокое, Core |
| services/ReschedulePresets.h/.cpp | Чистые правила пресетов переноса | высокое, Core |
| services/PomodoroTimer.h/.cpp | Фазы, часы, overtime, сигналы | высокое, QObject; зависит от AppSettings |
| services/AppSettings.h/.cpp | QSettings, темы, настройки таймера, shortcuts | высокое; QKeySequence требует Gui |
| services/EventReminder.h/.cpp | QTimer, опрос событий, дедупликация | среднее; выделить уведомляющий порт |
| services/NotificationService.h/.cpp | QSystemTrayIcon, QApplication/QStyle | низкое напрямую; desktop adapter |
| services/Theme.h | Цветовые токены QColor | высокое для Gui/QML |
| services/ThemeManager.h/.cpp | Палитра QApplication, QSS, themeChanged | разделить токены и Widgets adapter |
| ui/MainWindow.h/.cpp | Composition root, выбор, CRUD, обновления, Start/Complete, перенос, импорт, Pomodoro | извлечь сценарии, оставить Widgets shell |
| ui/CalendarView.h/.cpp, ICalendarPage.h | Переключатель, общий интерфейс навигации, диапазоны | контракты переиспользуемы; QWidget переписать поэтапно |
| ui/CalendarWidget.h/.cpp | Ранее реализованная сетка месяца, всё ещё в target | проверить usage; не удалять |
| ui/MonthView.h/.cpp, MonthDayCell.h/.cpp | Сетка месяца, custom paint, hit test | только логика/данные |
| ui/WeekView.h/.cpp, DayView.h/.cpp | Навигация и контейнер TimeGridView | контракт диапазона |
| ui/TimeGridView.h/.cpp | Геометрия, zoom, snap, drag/resize, hit testing, QPainter | выделить геометрию/валидацию; рендер заменить QML |
| ui/EventLayout.h/.cpp | Раскладка пересечений | высокий, Core, несмотря на папку ui |
| ui/NowView.h/.cpp | Карточки NOW из snapshot | модель переиспользуется |
| ui/PomodoroWidget.h/.cpp | Таймер/привязка к вхождению, кнопки, уведомления | вынести orchestration, таймер оставить |
| ui/EventDialog.h/.cpp | Форма и проверки заголовка/времени/повторов | вынести валидатор |
| ui/RescheduleDialog.h/.cpp | Пресеты и ручной перенос, UI-проверки | правила в сервис, форма QML позже |
| ui/SettingsDialog.h/.cpp, CategoryManagerDialog.h/.cpp | Настройки и CRUD категорий | контроллеры/сервисы, представления позже |

## Связность и известные риски
- MainWindow выполняет прикладные команды и выбирает ошибки/подтверждения: нельзя дублировать эту бизнес-логику в QML. EventDialog валидирует ввод; нужно обеспечить те же инварианты для обоих UI.
- EventManager совмещает persistence и use cases, синхронные запросы; thread affinity Qt SQL и единственное именованное соединение ограничивают параллельную работу.
- D3b: новая схема event_executions имеет pomodoros_completed; старую схему пока не мигрируют, MainWindow::onPomodoroCompletedForEvent вызывает legacy incrementPomodoroCount(eventId), хотя получает occurrenceDate. upsertExecution сохраняет новый счётчик. Не переносить дефект в QML; не распределять исторический общий счётчик по датам без доказательств.
- QTimer не гарантирует работу при закрытом приложении/Android Doze. Pomodoro использует wall/monotonic clock и умеет учитывать скачок/сон в рамках процесса; восстановление после kill не доказано. Нужен persisted session state и идемпотентность завершения.
- QSystemTrayIcon зависит от наличия tray; для Hyprland/Wayland проверять уведомления, глобальные shortcuts и протоколы порталов отдельно. Не менять систему на этапе аудита.
- Windows: пакетирование DLL и QSQLITE, пути, DPI, suspend/resume; Android: Qt kit/ABI, SDK/NDK/JDK, lifecycle, права уведомлений, storage, foreground/background policy. Все требуют реального прогона.
- Время: timezone сейчас хранится, но полноценная конвертация не подтверждена; DST, смена зоны, ночные интервалы, разные часы устройств. Не менять семантику без миграции.
- Sync: локальные integer IDs и отсутствие журнала изменений/версий, tombstones, конфликтов. Не копировать live SQLite-файл между устройствами; не использовать last-write-wins без согласованной политики. Предусмотреть идемпотентную доставку, офлайн-очередь, шифрование транспорта, авторизацию, восстановление и экспорт.
- Тестовое покрытие UI, CSV, layout и платформенных адаптеров отдельно не обнаружено в CTest; README содержит исторические секции, которые не всегда отражают текущий код.

## Предлагаемая архитектура (не реализована)
calendar_core (Core/Sql) → прикладные use cases / repository ports → adapters (SQLite, settings, clock, notifications, sync) → presentation controllers (QObject/QAbstractListModel) → Widgets либо Qt Quick. Gui-зависимые темы/shortcuts держать вне чистых доменных правил. Не требуется одномоментно вводить все абстракции.
1. CAL-01: независимый экспериментальный QML target, синтетическая БД; существующий target и тесты сохранить.
2. После подтверждения стека: общая библиотека из существующих файлов без изменения семантики; сначала извлечь pure rules и application façade. Тесты должны работать на той же реализации.
3. QML: NOW read-only → быстрые действия → сетка → редактор/категории → Pomodoro/настройки/CSV. Использовать стабильные роли occurrence key, immutable snapshots, единый сигнал обновления. Widgets сохраняется как fallback до явной приёмки parity.
4. Desktop Linux/Windows; затем Android с адаптивными видами. При работе обоих UI не допускать конкурирующих writers одного файла; один процесс/сессия либо согласованное транзакционное управление.
5. После стабилизации модели — журнал sync и серверный протокол, аналитика на фактических интервалах, интеграция ОС.
