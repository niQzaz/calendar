# ADR 0001 — UI stack
Status: PROPOSED / decision pending measured platform evidence.
Candidate: C++17, Qt 6.5+ (prototype minimum, not final platform pin), Qt Quick/QML, SQLite, CMake. Default Widgets build remains unchanged in intent. Prototype uses existing Event, Execution, EventManager, EventLayout, PomodoroTimer, AppSettings with process-isolated settings. No production DB.
Alternatives: retain Widgets (least desktop migration, mobile UX burden); Qt Quick (shared C++ domain, declarative adaptive UI, Qt Android deployment constraints); alternative cross-platform UI (larger integration/rewrite risk). No final KEEP_QT_QUICK/REVISE/REJECT before actual build, smoke, deployment and owner review.
| Evidence | Linux | Windows | Android |
|---|---|---|---|
| Qt version / compiler / CMake | pending | pending | pending |
| Baseline Widgets | CAL-00 pass (prior SHA) | pending | desktop only |
| Quick configure/build | NOT RUN | NOT RUN | NOT RUN |
| QML load / QSQLITE / offline | NOT RUN | NOT RUN | NOT RUN |
| Startup to first event processing | pending | pending | pending |
| Process memory / artifact size | pending | pending | pending |
| Native lifecycle / notification / touch | pending | pending | pending |
Linux: Wayland and offscreen smoke; Windows: Qt kit, DLL/QSQLITE packaging, DPI; Android: Qt kit, SDK/NDK/JDK, ABI, deployment plugin, app-private storage, touch, pause/resume, permissions/Doze. Foreground timer clock handling is not proof of process death recovery. Licensing and redistribution obligations (Qt modules and target distribution) to be checked before decision; no paid service introduced.
