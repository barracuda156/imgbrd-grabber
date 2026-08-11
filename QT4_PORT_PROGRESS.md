# Qt4 port — progress log

Append one dated entry per session. Corrections to `QT4_PORT_ANALYSIS.md` go here, not into that file.

---

## 2026-08-11 — WP0.1: moc4 sweep

**Status:** done (Sonnet-tier run complete; Fable-tier verdict on the 7–10 week estimate still outstanding — see below).

**moc used:** Qt 4.8.7 (`moc-qt4`, from Ubuntu's `libqt4-dev-bin` package, fetched from `old-releases.ubuntu.com` — no Qt4 toolchain was preinstalled in this environment and `QT4_PREFIX` was unset). Verified as a genuine, unmodified upstream binary (`Qt Meta Object Compiler version 63 (Qt 4.8.7)`), not built from source. Sufficient for this spike's purpose; a full `$QT4_PREFIX` is still needed for later WPs (qmake, uic, lrelease).

**Scope:** every header under `src/lib/src/` and `src/gui/src/` containing `Q_OBJECT` (`gui-qml`/`crash-reporter` are separate top-level dirs, already outside this scope) — **59 in lib + 72 in gui = 131 headers**. Full file list and per-file moc output committed under `src/e2e/qt4-spike/` is reproducible via:
```
QT4_MOC=/path/to/moc src/e2e/qt4-spike/moc4-sweep.sh [output-dir]
```

**Result: 131/131 OK. Zero moc failures, zero stderr output of any kind.**

Classification table (failure pattern → count → files): **empty — there were no failures to classify.** No candidate mitigations were tested since there was nothing to mitigate.

Spot-checks run to make sure this wasn't a silent false-pass:
- Generated `moc_*.cpp` outputs are non-trivial (2–3 KB each), not empty stubs.
- 40 of the 131 headers contain `override` on signal/slot declarations — moc4 tolerates it (treats it as a token it doesn't need to understand).
- Zero headers use `enum class`.
- Zero templated `Q_OBJECT` classes (the one construct moc genuinely cannot handle at all).
- No lambdas found inside `Q_OBJECT` class bodies.

**Correction to `QT4_PORT_ANALYSIS.md`:** §"`moc` 4 against C++11/14 headers" (line 241) states "176 `lib` headers plus 85 in `gui`" as the population moc touches. Those are counts of *all* `.h` files in those directories (verified: 175 in `lib/src`, 85 in `gui/src`), not headers containing `Q_OBJECT`. moc/AUTOMOC only ever runs on `Q_OBJECT`/`Q_GADGET` headers, which is the 131 actually swept here. Not a contradiction of the estimate, just a scope clarification for whoever reads that section next — the real denominator is 131, and it's now measured at 0 failures, not counted.

**What the next session needs to know:**
- **Fable-tier verdict is still open.** The analysis doc gated the 7–10 week estimate on this sweep's failure profile; the profile is now known (0 failures across the full corpus of C++11/14-flavored headers, including heavy `override` usage). Whether this closes out the moc-risk line item in the estimate, or whether Fable wants an independent check (e.g. against a different moc4 build, or by hand-inspecting a sample of the 40 `override`-bearing headers) is a decision for that verdict, not made here.
- Per the plan, WP1+ should not start until that verdict is logged.
- `QT4_PREFIX` remains unset in this environment — later WPs that need real `qmake`/`uic`/`lrelease` (not just `moc`) will hit the same gap; the `libqt4-dev-bin` / `qt4-dev-tools` .debs from `old-releases.ubuntu.com` are a viable unblock if no proper Qt4 prefix is provided (moc lives in `libqt4-dev-bin`, not `qt4-dev-tools` — the latter only ships assistant/linguist/qdoc3 etc.).
- Branch `qt4-port` was created from `master` in this session (no prior WP had done it) since WP0 output needed a home other than `master`.
