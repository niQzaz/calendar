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

## CAL-01D — Windows verification
Use native Windows, not WSL. First inventory in PowerShell:
```powershell
git --version
cmake --version
Get-Command qmake, qmake6, qt-cmake, cl, g++, ninja -ErrorAction SilentlyContinue | Select-Object Name, Source
Get-ChildItem C:\Qt -Directory -ErrorAction SilentlyContinue
```
If Qt is elsewhere, identify its kit root. Choose a matching compiler (MSVC kit with its Visual Studio developer shell, MinGW kit with matching MinGW on PATH); do not mix ABI/toolchains. No installation is authorized by this protocol.
Clone or fetch in Windows, use branch feat/cal-01-qt-quick-prototype, record git rev-parse HEAD and git status --short --branch. With the kit and generator selected, run separate Release build directories:
```powershell
cmake -S . -B build-cal01-win-base -DCMAKE_BUILD_TYPE=Release
cmake --build build-cal01-win-base --config Release --parallel 4
ctest --test-dir build-cal01-win-base -C Release -N
ctest --test-dir build-cal01-win-base -C Release --output-on-failure
cmake -S . -B build-cal01-win-quick -DCMAKE_BUILD_TYPE=Release -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON
cmake --build build-cal01-win-quick --config Release --parallel 4
ctest --test-dir build-cal01-win-quick -C Release -N
ctest --test-dir build-cal01-win-quick -C Release --output-on-failure
```
Set CMAKE_PREFIX_PATH to the installed Qt kit root and choose generator explicitly if needed. Stop on any nonzero exit code. Expected 5 and 6 suites, respectively. Locate CalendarQuickPrototype.exe (path differs by generator); use the matching kit's windeployqt with --qmldir pointing at prototype/ and --release on a COPY in a fresh deployment directory. Verify platform plugin, QSQLITE, QML imports, run --smoke and interactive GUI from deployment dir (ideally without Qt SDK PATH). Record Qt/compiler/CMake versions, actual executable/package sizes, startup and peak working set if available; capture manual checklist and offline test. No claim of Windows support until actual evidence. Android is separate.

## CAL-01E — Android verification
Android startup now runs the existing DemoController smoke assertions on an isolated disposable SQLite fixture before opening the normal demo. Expect CAL01_ANDROID_CORE_SMOKE_PASS followed by CAL01_ANDROID_QML_READY in application output/logcat; these markers do not certify touch, offline or process-death recovery. The probe adds work to Android startup measurements; do not directly compare them to desktop numbers. Desktop code path is unchanged.
### Environment / kit
Use Qt Creator's Android kit or the installed Qt for Android qt-cmake wrapper. Existing Android Studio SDK is reusable. Check the actual device ABI, installed SDK platforms, NDK and JDK; match the NDK/JDK requirements to the chosen Qt Android version. Desktop Qt alone is not an Android kit. Use the exact installed kit's NDK recommendation (Qt 6.12 documentation snapshots differ between r27c and r30). Prefer Qt Creator's kit-specific Android setup. JDK 21 is the conservative baseline; keep existing global Java unchanged.
Official references:
- https://doc.qt.io/qt-6/android-configure-dev-environment.html
- https://doc.qt.io/qtcreator/creator-how-to-set-android-preferences.html
- https://doc.qt.io/qt-6/android-building-projects-from-commandline.html
### Qt Creator (recommended if already installed)
Open CMakeLists.txt from the CAL-01 branch. Preferences > SDKs > Android (older versions: Devices > Android): check SDK/JDK paths and kit availability. Select an Android kit matching device ABI, preferably arm64-v8a if confirmed. In Projects > Build > CMake configuration set CALENDAR_BUILD_WIDGETS=OFF and CALENDAR_BUILD_QUICK_PROTOTYPE=ON. Use separate Android Debug build directory; leave desktop configurations intact. Connect authorized test device via USB debugging, select it and run. Qt Creator packages and deploys the debug APK. Do not install new SDK packages without owner approval.
### Command line (Linux, illustrative paths to replace with actual kit paths)
```fish
set sdk $HOME/Android/Sdk
set qt_android /path/to/Qt/version/android_arm64_v8a
set ndk $sdk/ndk/REPLACE_WITH_KIT_NDK_VERSION
$qt_android/bin/qt-cmake -S . -B build-cal01-android -GNinja \
  -DANDROID_SDK_ROOT=$sdk -DANDROID_NDK_ROOT=$ndk \
  -DCALENDAR_BUILD_WIDGETS=OFF -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON \
  -DCMAKE_BUILD_TYPE=Debug
and cmake --build build-cal01-android --target apk --parallel 4
```
Substitute the exact installed kit's NDK version. Ensure JAVA_HOME refers to the matching JDK. Find the generated APK within the build directory; do not guess the APK name or package ID. Use Qt Creator to deploy or adb install the confirmed debug APK. Capture only the app-specific output (Qt Creator Application Output or logcat filtered by app PID); avoid dumping unrelated private logs. Record SHA, kit version, SDK/NDK/JDK, device ABI/API, APK bytes, build result and markers.
### Device checklist
1. Install and launch; both core smoke and QML ready markers must appear. If either is missing, record the reason/error, not PASS.
2. Select an event by touch, Start, Complete, reopen demo DB, confirm status; verify scrolling and overlapping lanes on phone.
3. Start Pomodoro, press Home for about 15 seconds, return to the app, check countdown and CAL01_ANDROID_STATE output; pause/reset.
4. Temporarily enable airplane mode manually and repeat local actions; restore connectivity after the check. Do not test a personal database.
5. Close/relaunch: a fresh demo is expected; persistent state across process death is deliberately not implemented. This is not a lifecycle recovery pass.
6. Record APK size, startup log and any crashes or layout defects. No final UI design acceptance at CAL-01E.
