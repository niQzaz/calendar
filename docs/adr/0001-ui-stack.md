# ADR 0001 — UI stack
Status: PROPOSED / decision pending measured platform evidence.
Candidate: C++17, Qt 6.5+ (prototype minimum, not final platform pin), Qt Quick/QML, SQLite, CMake. Default Widgets build remains unchanged in intent. Prototype uses existing Event, Execution, EventManager, EventLayout, PomodoroTimer, AppSettings with process-isolated settings. No production DB.
Alternatives: retain Widgets (least desktop migration, mobile UX burden); Qt Quick (shared C++ domain, declarative adaptive UI, Qt Android deployment constraints); alternative cross-platform UI (larger integration/rewrite risk). No final KEEP_QT_QUICK/REVISE/REJECT before actual build, smoke, deployment and owner review.
| Evidence | Linux | Windows | Android |
|---|---|---|---|
| Qt version / compiler / CMake | Qt 6.12.1 / GNU 16.2.1 / 4.5.1 (Arch) | pending | pending |
| Baseline Widgets | Debug PASS, 5/5 CTest, 0.30s | pending | desktop only |
| Quick configure/build | Debug 6/6 0.50s; Release 6/6 0.49s | Owner reports working; build/CTest logs absent | NOT RUN |
| QML load / QSQLITE / offline | Explicit Wayland GUI + fixture smoke PASS; general manual success owner-reported (individual checklist not exported); network-off pending | Runtime owner-reported; individual checks not evidenced | NOT RUN |
| Startup to first event processing | 359 ms Debug; 335 ms Release Wayland (single samples); Release offscreen n=5 mean 183.8 ms, median 186 ms | pending | pending |
| Process memory / artifact size | Release offscreen n=5 mean peak RSS 73.52 MiB (73.32–73.88); Release binaries 703392 B Widgets / 400904 B Quick | pending | pending |
| Native lifecycle / notification / touch | pending | pending | pending |
Linux: offscreen smoke PASS; explicit Wayland launch PASS; Windows: Qt kit, DLL/QSQLITE packaging, DPI; Android: Qt kit, SDK/NDK/JDK, ABI, deployment plugin, app-private storage, touch, pause/resume, permissions/Doze. Foreground timer clock handling is not proof of process death recovery. Licensing and redistribution obligations (Qt modules and target distribution) to be checked before decision; no paid service introduced.

Linux evidence: owner-provided terminal output and screenshot, expected source commit 8dc59afd66d513bfa3b072438fb813e40a6a8a1c (local HEAD not printed); see CAL-01 stage report. No final architecture decision yet. Release build verified at 79d7c6ec6c7fdfa063dc0e32b8dc09886d8a4a56. Repeated Release offscreen benchmark 5/5 PASS after documentation-only update to 2cce3cd2f66f50595aa9a423c196b479af864a48; mean elapsed 0.2876 s, mean peak RSS 73.52 MiB. Packaging size, Windows/Android, explicit network-off and licensing review remain pending.

Windows update 2026-12-15: owner reports working application but explicitly rejects visual design. Windows technical gate PARTIAL until evidence is recorded or an exception accepted. Prototype visual appearance is not an architecture acceptance criterion; redesign from scratch at CAL-04/05, reusing existing domain services. Final stack decision remains PROPOSED.

Android preparation: existing core smoke will execute on a separate temporary fixture at native Android startup; QML load and application-state markers allow device evidence collection. No Android build/APK/runtime result yet; desktop metrics exclude this extra Android-only startup work. See CAL-01E protocol.
