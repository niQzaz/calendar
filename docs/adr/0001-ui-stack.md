# ADR 0001 — UI stack
Status: PROPOSED / decision pending measured platform evidence.
Candidate: C++17, Qt 6.5+ (prototype minimum, not final platform pin), Qt Quick/QML, SQLite, CMake. Default Widgets build remains unchanged in intent. Prototype uses existing Event, Execution, EventManager, EventLayout, PomodoroTimer, AppSettings with process-isolated settings. No production DB.
Alternatives: retain Widgets (least desktop migration, mobile UX burden); Qt Quick (shared C++ domain, declarative adaptive UI, Qt Android deployment constraints); alternative cross-platform UI (larger integration/rewrite risk). No final KEEP_QT_QUICK/REVISE/REJECT before actual build, smoke, deployment and owner review.
| Evidence | Linux | Windows | Android |
|---|---|---|---|
| Qt version / compiler / CMake | Qt 6.12.1 / GNU 16.2.1 / 4.5.1 (Arch) | pending | pending |
| Baseline Widgets | Debug PASS, 5/5 CTest, 0.30s | pending | desktop only |
| Quick configure/build | Debug 6/6 0.50s; Release 6/6 0.49s | NOT RUN | NOT RUN |
| QML load / QSQLITE / offline | Explicit Wayland GUI + fixture smoke PASS; manual checklist 8/8 owner-reported; network-off pending | NOT RUN | NOT RUN |
| Startup to first event processing | 359 ms Debug; 335 ms Release Wayland, one sample each | pending | pending |
| Process memory / artifact size | RSS pending (GNU time absent); Release binaries 703392 B Widgets / 400904 B Quick | pending | pending |
| Native lifecycle / notification / touch | pending | pending | pending |
Linux: offscreen smoke PASS; explicit Wayland launch PASS; Windows: Qt kit, DLL/QSQLITE packaging, DPI; Android: Qt kit, SDK/NDK/JDK, ABI, deployment plugin, app-private storage, touch, pause/resume, permissions/Doze. Foreground timer clock handling is not proof of process death recovery. Licensing and redistribution obligations (Qt modules and target distribution) to be checked before decision; no paid service introduced.

Linux evidence: owner-provided terminal output and screenshot, expected source commit 8dc59afd66d513bfa3b072438fb813e40a6a8a1c (local HEAD not printed); see CAL-01 stage report. No final architecture decision yet. Release build verified at 79d7c6ec6c7fdfa063dc0e32b8dc09886d8a4a56. Repeated benchmark, RSS, packaging size, Windows/Android and licensing review remain pending.
