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

## CAL-01C — reproducible Linux measurements (fish)
Run from the prototype branch. Record the exact HEAD and local changes. Do not install packages automatically.
```fish
git rev-parse HEAD
git status --short --branch
echo $XDG_SESSION_TYPE
cmake -S . -B build-cal01-release -DCMAKE_BUILD_TYPE=Release -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON
and cmake --build build-cal01-release --parallel 4
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal01-release --output-on-failure
```
After successful build, five offscreen smoke samples (if GNU time is installed):
```fish
for i in (seq 1 5)
    echo "RUN $i"
    env QT_QPA_PLATFORM=offscreen /usr/bin/time -f 'elapsed=%e s peak_RSS=%M KiB exit=%x' ./build-cal01-release/prototype/CalendarQuickPrototype --smoke
end
stat -c '%n %s bytes' build-cal01-release/QtCalendarApp build-cal01-release/prototype/CalendarQuickPrototype
```
Confirm explicit Wayland backend (close window manually after checking selection, complete, reopen, timer start/pause/reset):
```fish
env QT_QPA_PLATFORM=wayland ./build-cal01-release/prototype/CalendarQuickPrototype
```
The smoke benchmark includes fixture creation, QML loading, assertions and exit; internal startup-to-first-events ms is a different metric, neither measures first rendered frame. RSS is process peak, not steady-state memory; file size excludes shared Qt libraries and packaging. Do not claim cross-platform performance from these numbers.

### Fallback if GNU time is missing (Linux, Python 3)
Save as a temporary script or run with python3; no package installation. os.wait4 supplies per-child peak RSS on Linux (KiB). The child inherits stdout/stderr, so startup log is visible.
```python
import os
import time
import sys

exe = "./build-cal01-release/prototype/CalendarQuickPrototype"
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
for i in range(1, 6):
    print(f"RUN {i}", flush=True)
    start = time.perf_counter()
    pid = os.posix_spawn(exe, [exe, "--smoke"], env)
    _, status, usage = os.wait4(pid, 0)
    code = os.waitstatus_to_exitcode(status)
    print(f"elapsed={time.perf_counter()-start:.3f} s peak_RSS={usage.ru_maxrss} KiB exit={code}", flush=True)
    if code:
        sys.exit(1)
```
