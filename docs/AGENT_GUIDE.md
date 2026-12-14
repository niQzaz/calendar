# Agent guide
## Перед изменениями
1. Прочитать AGENTS.md и актуальный stage spec. Проверить git status --short --branch, git log -1, git remote -v (не публиковать credential URL), сравнить с origin/main. Не сбрасывать dirty files.
2. Отдельная ветка от согласованного SHA. Новые правки не должны затрагивать unrelated code. Не merge, не force-push.
3. Зафиксировать OS, compiler, CMake, Qt version, QSQLITE driver и toolchain. Не устанавливать пакеты/не менять ОС автоматически.
## Проверки
В отдельном worktree или clone, вне личных директорий приложения:
```sh
git rev-parse HEAD
git status --short --branch
cmake -S . -B build-cal -DCMAKE_BUILD_TYPE=Debug
cmake --build build-cal --parallel
ctest --test-dir build-cal -N
ctest --test-dir build-cal --output-on-failure
```
Проверять exit каждой команды. Не запускать CTest после неуспешной сборки и не принимать 0 tests. Ожидается 5 baseline suites; сохранить полный stdout/stderr и individual Qt Test totals. При headless Linux можно явно выставить QT_QPA_PLATFORM=offscreen, записать это в evidence. Проверить тестовый source на QSettings/SQL isolation; для smoke запуска использовать временные XDG_DATA_HOME/XDG_CONFIG_HOME/XDG_CACHE_HOME на Linux, на Windows — отдельный тестовый профиль или согласованный sandbox; не запускать приложение против личной БД. Не полагаться только на XDG для Windows.
Проверить наличие драйвера QSQLITE в тестовой среде, не удалять настоящую БД даже по совету исторического README.
## Evidence
Записать SHA, даты, команды, exit codes, logs, тесты passed/failed/skipped/not run, ручные сценарии, отклонения, риски. Различать dependency probe, полную сборку, CTest, статический анализ. Секреты и личные данные редактировать до публикации. Если сборка блокирована, сохранить точную ошибку и следующий воспроизводимый шаг; не придумывать pass.
## Завершение
Один понятный commit или несколько логических; проверить diff и рабочее дерево, предоставить ссылку на branch/commit и следующий stage. Попросить приёмку владельца; main неизменён.
