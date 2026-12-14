# CAL-01 — isolated feasibility prototype
Experimental target, not production UI. Fixed demo day/time for deterministic NOW. Database and settings are created inside QTemporaryDir, no production path parameter. Reopen checks persistence across SQLite connection reopen in the same process; process restart persistence deliberately not provided by this disposable fixture. Timer uses existing PomodoroTimer, independent of selected event. Existing EventLayout computes lanes. Prototype includes no network/sync.
## Linux (fish)
```fish
cmake -S . -B build-cal01-base -DCMAKE_BUILD_TYPE=Debug
and cmake --build build-cal01-base --parallel 4
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal01-base --output-on-failure
```
```fish
cmake -S . -B build-cal01-quick -DCMAKE_BUILD_TYPE=Debug -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON
and cmake --build build-cal01-quick --parallel 4
and ctest --test-dir build-cal01-quick -N
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal01-quick --output-on-failure
```
Expected: baseline 5 suites; Quick build 6 suites including test_quick_prototype_smoke if Qt Test available. Inspect smoke stdout: `ctest --test-dir build-cal01-quick -R test_quick_prototype_smoke -V`. Requires Qt 6.5+ Quick, Qml, QuickControls2, SQL driver and Qt Test. Missing dependency = blocker, do not install without approval.
Interactive: `./build-cal01-quick/prototype/CalendarQuickPrototype`. Verify cards, overlaps, minute-precision 12:07–13:12, select/start/complete, reopen, timer pause/reset. Only the synthetic fixture changes. For strict offscreen smoke inspect CAL01_SMOKE_PASS and warnings. Startup log measures process startup to QML load/first processEvents, not time to visible rendered frame. Record actual Qt/CMake/compiler versions, /usr/bin/time -v smoke memory (if available), binary size, and Wayland run; no SLA set.
Windows: use installed desktop Qt 6.5+ kit and its matching compiler, configure with Qt kit CMAKE_PREFIX_PATH if necessary; same options and CTest, then deploy with kit's windeployqt and verify QSQLITE and QML imports on clean environment. No result claimed.
Android: use Android Qt kit's qt-cmake, compatible SDK/NDK/JDK and ABI; set -DCALENDAR_BUILD_WIDGETS=OFF -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON. Use kit deployment tooling to produce/install a debug APK on a test device, inspect logs and lifecycle. Desktop tests are not built on Android. No APK or compatibility claim until actual test.
