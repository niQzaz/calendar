# CAL-02 — Shared core / application façade (LINUX QUICK PASS; FINAL GATE OPEN)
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

## CAL-02A — Linux regression evidence (2026-12-16)
Owner terminal output: GNU 16.2.1, CMake 4.5.1 (prompt), Debug. Default configure 1.7 s, generate 0.1 s, build PASS, CTest 5/5 PASS (0.30 s). Quick configure 2.1 s, generate 0.1 s, build PASS, CTest 6/6 PASS (0.51 s). Both static libraries linked; existing EventDialog.cpp:99 hex escape warning unchanged. Worktree path and branch match instructions, exact local HEAD not printed; expected 8877734. CAL-02A Linux gate PASS on supplied evidence; new platform regressions not tested.
## CAL-02B — implementation
Non-owning CalendarCommands in calendar_core, stable OccurrenceKey (id + date), explicit result for invalid key/time, unavailable occurrence and rejected backend command. NOW delegates existing snapshot, start/complete use EventManager transition rules. Both Widgets and prototype route user commands through façade; demo seed stays direct fixture setup; no SQL/schema or UI changes. Guard rejects orphan writes from missing/deleted/excluded occurrence via façade; raw EventManager APIs intentionally unchanged. Rejected deliberately combines storage/transition failure because current backend bool API cannot distinguish. OccurrenceUnavailable can include failed lookup. CAL-02C will handle broader validation, not duplicated transition rules. Added four synthetic in-memory tests in test_calendar_commands; existing suites untouched. Agent lacks Qt SDK; build and CTest NOT RUN, pending owner local verification, expected 6/6 default and 7/7 Quick. CAL-02C not started.

## CAL-02B — Linux evidence (2026-12-16)
Owner reported Quick CTest 7/7 PASS, 0 failed, 0.49 s; new commands suite 0.02 s, QML smoke 0.19 s. Combined Quick configuration covers all six desktop suites and smoke. Separate default configuration output, exact local HEAD and platform build evidence not supplied; expected fb770ae. Proceed to CAL-02C on successful combined Linux regression, retain outstanding default/platform verification.
## CAL-02C — shared event validation implementation
Pure validateEvent returns explicit validation enum for title, dates, valid ordered times, recurrence enum, positive custom interval and end date not before anchor. Widgets dialog and EventManager add/update use one rule set; CSV writes pass same backend guard, parsing/format-specific diagnostics unchanged. No new upper limit for custom recurrence, no overnight representation change, no validation of existing rows on read, no schema migration. Invalid legacy events may require correction before edits/reschedule; do not rewrite stored data. Existing history guards retained. Widgets create/import report actual persistence failures; fix existing hex escape warning in touched EventDialog. New synthetic in-memory test_event_validation covers positive cases, ten invalid rows and no-write/history preservation. No changes to existing test cases. Agent Qt SDK absent, compile/CTest NOT RUN. Expected default 7/7, Quick 8/8. CAL-02D pending. Full Windows/Android regression gate remains open.

## CAL-02C — Linux evidence (2026-12-16)
Owner Quick CTest output: 8/8 PASS, 0 failed, total 0.49 s; event validation 0.02 s, QML smoke 0.18 s. Exact local HEAD not printed; expected a12e3c8. Default configuration and Windows/Android CAL-02 checks remain open.
## CAL-02D — migration preparation
Added explicit SchemaMigrator (trusted contiguous version callbacks, PRAGMA user_version, one transaction for all pending steps, integrity_check before/after, reject future version, rollback on SQL failure). Baseline v1 verifies required column presence of normalized current/legacy schema; optional occurrence Pomodoro column deliberately not required. It does not validate all constraints or semantics, and is not a production migration. No call from EventManager/startup; existing legacy initialization remains unchanged and outside runner. No production DB or schema changes, no historical counter redistribution. Five synthetic tests: current schema/reopen/idempotency, old fixture normalization/unknown fields/history/counter/closed-file backup and restore, multi-step rollback of DDL/DML/version, future version/invalid registry, incomplete baseline rejection. Explicit backup/restore and CAL-03 activation constraints in DATA_MODEL. Qt SDK absent in agent environment; compile/CTest NOT RUN. Expected default 8/8, Quick 9/9. CAL-02D awaits Linux regression; final CAL-02 gate requires default configuration plus Windows/Android build evidence or owner exception and explicit acceptance. CAL-03 not started.

## CAL-02D — Linux evidence (2026-12-17)
Owner provided CTest output from build-cal02-quick: 9/9 suites PASS, 0 failed, total 0.30 s. test_schema_migrations 0.01 s; test_quick_prototype_smoke 0.10 s. All original five suites and three new suites passed together with prototype smoke. Expected source HEAD 3e7917bf037fb16ddd72d7609b71b89f920ea13e; exact local SHA, build stdout, and exit code not separately printed in supplied excerpt. This is owner-provided Linux CTest evidence, not agent or CI execution. CAL-02A/B/C/D combined Linux tests PASS. Migration runner still not called from production startup; no personal database accessed.
## Final gate
- Latest default configuration without QML: expected 8/8; last separately evidenced default build was CAL-02A (5/5).
- Windows and Android build regression on CAL-02 source: NOT RUN / not evidenced. CAL-01 residual deferral does not automatically waive these new checks. Owner may explicitly defer them to CAL-10/12; do not mark unrun tests PASS.
- Await owner acceptance and merge authorization after remaining checks or explicit exception. No merge or CAL-03 implementation yet. Draft CAL-03 spec prepared only.
