# CAL-02 — Shared core / application façade (READY)
Prerequisite: CAL-01 accepted by owner 2026-12-16; merge explicitly authorized. Start from verified merge commit on separate branch.
## First increment CAL-02A
Extract common existing Event, Execution, EventManager, EventLayout and other reusable non-Widgets implementations into shared static library targets with explicit Qt Core/Sql/Gui dependencies as required by actual headers. Do not introduce Widgets into mobile target. Retain original source paths and behavior; link Widgets, Quick prototype and five existing suites to shared implementation rather than duplicate compilation. Inspect test target source dependencies first; do not force unrelated modules into core. Preserve default Widgets ON / Quick OFF and Android prototype-only options.
## Subsequent increments
CAL-02B application façade for NOW and occurrence commands, stable occurrence key and explicit errors; existing rules reused, no UI redesign. CAL-02C shared validation and regression parity. CAL-02D synthetic legacy/current schema fixtures, migration versioning/rollback design and tests; schema changes separately scoped, no personal DB. CAL-03 owns D3b/persisted timer.
## Gate
Linux default build 5/5 suites, Quick build 6/6 or more with new tests; no regressions; Android APK and Windows build evidence or explicitly approved exception. CAL-01 residual checks deferred to CAL-10/12; no blanket waiver of CAL-02 regressions. Record exact SHA, commands and exit codes. No production data, no changes to visual design or sync. Do not remove Widgets fallback. Owner acceptance before merge.

## CAL-02A — implementation 2026-12-16
Base: accepted CAL-01 merge 8240eb12d424b1ea92319bfa06bd6abc02a74712. Branch feat/cal-02-shared-core.
- calendar_core STATIC: Event, Execution, EventManager, CsvImporter, ReschedulePresets, EventLayout (Qt Core/Sql). calendar_runtime STATIC: AppSettings, PomodoroTimer (Qt Core/Gui; explicit Q_OBJECT header for automoc). PUBLIC include directory src and target dependencies; PIC ON for Android shared-library linkage.
- Widgets and Quick link these same libraries; all five existing suites link relevant library. Source paths, function bodies, SQL schema, UI, test cases, CMake option defaults, Android guard and sixth smoke registration unchanged.
- Static checks PASS: every original desktop .cpp preserved, shared implementation entries unique, no duplicate compilation in prototype/test target declarations, all five suite names retained, options/Android guard preserved. This is not a compiler or CTest result.
- Agent environment CMake 3.31.6, Qt6 development config and qmake6 absent; direct GitHub clone blocked by DNS. Source retrieved/updated via GitHub connector; actual build/CTest NOT RUN. Status BLOCKED on Linux regression evidence; CAL-02B not started. No new platform test waiver inferred.
### Local verification (fish, from clean worktree)
```fish
git rev-parse HEAD
git status --short --branch
cmake -S . -B build-cal02-base -DCMAKE_BUILD_TYPE=Debug
and cmake --build build-cal02-base --parallel 4
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal02-base --output-on-failure
cmake -S . -B build-cal02-quick -DCMAKE_BUILD_TYPE=Debug -DCALENDAR_BUILD_QUICK_PROTOTYPE=ON
and cmake --build build-cal02-quick --parallel 4
and env QT_QPA_PLATFORM=offscreen ctest --test-dir build-cal02-quick --output-on-failure
```
Expected 5/5 and 6/6. No personal DB or settings accessed by fixture tests.
