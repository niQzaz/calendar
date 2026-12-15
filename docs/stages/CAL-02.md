# CAL-02 — Shared core / application façade (DRAFT)
Prerequisite: CAL-01 accepted and merged by explicit owner authorization; branch from accepted main. Do not implement before gate.
## First increment CAL-02A
Extract common existing Event, Execution, EventManager, EventLayout and other reusable non-Widgets implementations into shared static library targets with explicit Qt Core/Sql/Gui dependencies as required by actual headers. Do not introduce Widgets into mobile target. Retain original source paths and behavior; link Widgets, Quick prototype and five existing suites to shared implementation rather than duplicate compilation. Inspect test target source dependencies first; do not force unrelated modules into core. Preserve default Widgets ON / Quick OFF and Android prototype-only options.
## Subsequent increments
CAL-02B application façade for NOW and occurrence commands, stable occurrence key and explicit errors; existing rules reused, no UI redesign. CAL-02C shared validation and regression parity. CAL-02D synthetic legacy/current schema fixtures, migration versioning/rollback design and tests; schema changes separately scoped, no personal DB. CAL-03 owns D3b/persisted timer.
## Gate
Linux default build 5/5 suites, Quick build 6/6 or more with new tests; no regressions; Android APK and Windows build evidence or explicitly approved exception. Record exact SHA, commands and exit codes. No production data, no changes to visual design or sync. Do not remove Widgets fallback. Owner acceptance before merge.
