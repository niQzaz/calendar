# ADR 0001 — UI stack
Status: PROPOSED / decision pending measured platform evidence.
Candidate: C++17, Qt 6.5+ (prototype minimum, not final platform pin), Qt Quick/QML, SQLite, CMake. Default Widgets build remains unchanged in intent. Prototype uses existing Event, Execution, EventManager, EventLayout, PomodoroTimer, AppSettings with process-isolated settings. No production DB.
Alternatives: retain Widgets (least desktop migration, mobile UX burden); Qt Quick (shared C++ domain, declarative adaptive UI, Qt Android deployment constraints); alternative cross-platform UI (larger integration/rewrite risk). No final KEEP_QT_QUICK/REVISE/REJECT before actual build, smoke, deployment and owner review.
| Evidence | Linux | Windows | Android |
|---|---|---|---|
| Qt version / compiler / CMake | Qt 6.12.1 / GNU 16.2.1 / 4.5.1 (Arch) | pending | pending |
| Baseline Widgets | Debug PASS, 5/5 CTest, 0.30s | pending | desktop only |
| Quick configure/build | Debug PASS, 6/6 CTest, 0.50s | NOT RUN | NOT RUN |
| QML load / QSQLITE / offline | GUI visible + fixture smoke PASS; explicit network-off test pending | NOT RUN | NOT RUN |
| Startup to first event processing | 359 ms, one interactive Debug sample | pending | pending |
| Process memory / artifact size | pending | pending | pending |
| Native lifecycle / notification / touch | pending | pending | pending |
Linux: offscreen smoke PASS; interactive GUI visible, explicit Wayland backend verification pending; Windows: Qt kit, DLL/QSQLITE packaging, DPI; Android: Qt kit, SDK/NDK/JDK, ABI, deployment plugin, app-private storage, touch, pause/resume, permissions/Doze. Foreground timer clock handling is not proof of process death recovery. Licensing and redistribution obligations (Qt modules and target distribution) to be checked before decision; no paid service introduced.

Linux evidence: owner-provided terminal output and screenshot, expected source commit 8dc59afd66d513bfa3b072438fb813e40a6a8a1c (local HEAD not printed); see CAL-01 stage report. No final architecture decision yet. Release measurements, process memory, artifact size, Windows/Android and licensing review remain pending.
