# Qt4 port — execution plan (work packages for delegated sessions)

**Companion to `QT4_PORT_ANALYSIS.md`** — read that first, every session. It contains the verified API tallies, the target matrix, and the rationale behind every decision here. Do not re-derive or re-litigate settled decisions (see also the memory files: macOS-only, PPC/10.6 native, shim-first, video postponed).

## How to use this document

- **One session = one work package (WP)** unless a WP is marked as batchable with its neighbor. Finish, verify, log, commit, stop.
- **Branch:** all work on `qt4-port` (create from `master` in WP1.0 if absent). Commit per WP with the WP id in the message (`WP2.3: PCRE2-backed QRegularExpression shim`). Never commit to `master`. Do not push unless the maintainer asked.
- **Progress log:** append a dated entry to `QT4_PORT_PROGRESS.md` (create on first use) at the end of every session: WP id, status (done / partial / blocked), findings, deviations from this plan, and anything the next session must know. Corrections to the analysis doc go in the log, not into `QT4_PORT_ANALYSIS.md`.
- **Keep diffs rebaseable:** no reformatting, no unrelated cleanups, no dependency bumps. Shims preserve the Qt5/6 API shape at call sites (established direction — the whole point is 0-file edits wherever possible).
- **Verification is part of the WP.** A WP without its acceptance criteria met is "partial", never "done".

## Tier legend

| Tag | Meaning |
|---|---|
| `[Sonnet]` | Mechanical or fully specified. Follow the recipe; escalate surprises rather than improvising. |
| `[Opus]` | Implementation judgment within a given design. |
| `[Fable-review]` | Implemented by Opus/Sonnet, **but a Fable session must review the diff before the WP counts as done**. Review focus points are listed in the WP. |
| `[Fable-tier]` | Fable designs/implements/decides directly. Do not attempt in a Sonnet/Opus session. |

**Escalation triggers (any tier):** stop and mark blocked-for-Fable when (a) a shim would require guessing semantics not specified here or in the analysis doc; (b) a test regresses with no obvious cause; (c) anything smells endianness-related (works on x86, fails on PPC); (d) a GC / object-lifetime crash appears in the JS layer; (e) the scope of a WP turns out ≥2× the estimate.

## Environment prerequisites (maintainer fills in / session asks if missing)

```
QT4_PREFIX=            # Qt4 install (qmake, moc, uic, lrelease)
PCRE2_PREFIX=          # or system pkg-config
PPC_HOST=              # PPC 10.6 box reachable for test runs (ssh or manual hand-off)
X86_HOST=              # oldest Intel target box for TLS / smoke checks (can be dev box)
FIXTURE_DIR=           # where downloaded API/HTML fixtures live (create under src/lib/tests/resources if absent)
```

If a WP needs a box you can't reach, do everything up to the run, package the artifact + exact commands, and log it as pending-manual-run.

---

## WP0 — Spikes (gate everything; do first; no Phase-1+ work before verdicts)

### WP0.1 — moc4 sweep `[Sonnet run → Fable-tier verdict]`
Run `$QT4_PREFIX/bin/moc` over every header containing `Q_OBJECT` in `src/lib/src/` and `src/gui/src/` (skip `gui-qml`, `crash-reporter`). Script it; collect stderr per file.
- Classify failures by pattern (e.g. chokes on `override`, on lambdas in headers, on `enum class`, on default member init, on includes). Produce a table: pattern → count → file list.
- Test candidate mitigations on 2–3 representative failures only: `#ifdef Q_MOC_RUN` shielding, moving offending code out of the class body, `Q_MOC_RUN`-guarded includes.
- **Acceptance:** classification table + mitigation notes in the progress log.
- **Verdict is Fable-tier:** whether the failure profile keeps the 7–10 week estimate, and which mitigation becomes policy. Do not start WP1 before this verdict is logged.

### WP0.2 — QtScript spike `[Sonnet build → Fable-tier verdict]`
Small qmake/CMake harness linking Qt4 QtScript. Checklist against a bare `QScriptEngine`:
1. `JSON.parse`/`JSON.stringify` round-trip on a **real Danbooru API response** (fetch one page of `https://danbooru.donmai.us/posts.json` as fixture).
2. `Object.keys`, `Array.isArray`, `Object.defineProperty`, object-literal getters.
3. `Date.parse("2024-01-15T05:00:00.000-04:00")` — E621's format; old JSC's ISO parser had gaps around offset+milliseconds.
4. Thrown errors: confirm the returned exception value has a `lineNumber` property (`js-helpers.cpp:26` and `javascript-source-engine.cpp` read it).
5. `"use strict"` prologue is tolerated as a no-op.
6. Evaluate compiled `helper.js` (build via `cd src/sites && npm install && npm run build`) after creating `var Grabber = {};` and a `console` stub — it must load without error. Prepend a 10-line `String.prototype.includes/startsWith/endsWith` polyfill.
7. Evaluate 2 JSON-based models end-to-end (Danbooru, E621): apply the `export var source = ` → `return ` wrap hack from `javascript-source-engine.cpp:47`, then call `source.apis.json.search.parse` (check exact key names in the model) on the fixture. `Grabber.regexMatches`-dependent sites are **out of scope here** — that path is exercised after WP2.3.
- **Acceptance:** per-item pass/fail table + harness committed under `src/e2e/qt4-spike/` (or scratch, but commit it — WP2.4 reuses it).
- **Verdict is Fable-tier:** QtScript vs QuickJS fallback. Known cheap fixes (the 3 `includes` polyfills, a `Date.parse` ISO shim) do NOT trigger the fallback; anything structural (JSON broken, enumeration order wrong, error objects unusable) does.

### WP0.3 — lexbor on big-endian `[Sonnet]`
In a qemu-user Debian chroot (s390x is easiest) or directly on `$PPC_HOST`: build `src/lib/vendor/lexbor` (or fetch the same version) and run its test suite.
- **Acceptance:** suite result logged. Failures → itemize and escalate to Fable (do not patch lexbor yourself).

### WP0.4 — TLS + CA bundle probe `[Sonnet]`
Standalone Qt4 QNAM harness: GET `https://danbooru.donmai.us/` and one Let's Encrypt site, (a) with system trust, (b) with curl's `cacert.pem` installed via `QSslSocket::setDefaultCaCertificates`. Run on the oldest available target box.
- **Acceptance:** confirmation that (b) verifies on old trust stores and TLS 1.2 + SNI works through the existing Qt4+OpenSSL 1.1 build. This de-risks WP3.5 to pure integration.

---

## WP1 — Make it configure (after WP0 verdicts)

### WP1.0 — Branch + tree strip `[Sonnet]`
Create `qt4-port`. Delete: `src/gui-qml/`, `src/crash-reporter/`, Breakpad references, Android/Windows/iOS blocks (`gui/vendor/winextras`, `lib/src/windows-file-property.*`, `lib/src/windows-url-protocol.*`, per-platform CMake branches), `src/gui/src/sources/webview-window.*` including the `.ui`. Remove them from CMake in the same commit.

### WP1.1 — CMake → FindQt4 `[Opus]`
`find_package(Qt4 REQUIRED QtCore QtGui QtNetwork QtScript QtSql QtXml)` (+ QtTest for tests); `qt_add_executable` → `add_executable`; keep `AUTOMOC`/`AUTOUIC`/`AUTORCC` (they work with Qt4); `qt_add_translation` → `qt4_add_translation`; drop Qt6-only CMake (version-less `Qt::` targets, `qt_standard_project_setup`, etc.). Wire `$PCRE2_PREFIX` in now (used from WP2.3).
- **Acceptance:** `cmake` configures against Qt4 with zero Qt6 references; `make` fails (expected). Log a census of the first ~100 distinct compile errors — it drives WP2.2's checklist ordering.

---

## WP2 — Shims (the 0-file-edit layer)

### WP2.1 — qjson4 `[Sonnet; Opus if API gaps]`
Vendor https://github.com/eteran/qjson4 under `src/lib/vendor/qjson4/`, add to CMake, make `QJson*` includes resolve to it. Verify `QJsonValue::fromVariant`/`toVariant` exist (6 + 9 call sites); if absent, implement in the vendored copy `[Opus]`.
- **Acceptance:** a standalone Catch2 test (place in `src/lib/tests/src/`) parsing + re-serializing a Danbooru fixture passes, built against Qt4.

### WP2.2 — `qt4compat.h` `[Sonnet, three exceptions Opus]`
One header, force-included via `target_compile_options(-include qt4compat.h)` on lib/gui/cli. Items and mappings per the analysis table: `QStringLiteral`, `QUrlQuery` (wrapper over `QUrl::queryItems`), `QStandardPaths`→`QDesktopServices::storageLocation`, `QScreen`→`QDesktopWidget`, `QRandomGenerator`→`qrand`, `QGuiApplication`→`QApplication`, `QStyleHints::colorScheme` stub → light.
Opus-tier items (correctness-subtle, still small):
- `QSaveFile` → temp-file + atomic rename, preserving the commit()/cancelWriting() contract (`file-utils.cpp:92`).
- `QTimeZone` → fixed-offset emulation for the two call sites (`meta-filter.cpp`, `filename-execution-visitor.cpp:212`) — check what the call sites actually need before generalizing.
- `QCollator` numeric mode → natural-sort comparator (`filename.cpp:210`).
- `QCryptographicHash::Sha256` → OpenSSL EVP (OpenSSL is already linked; do not vendor a SHA-256).
- **Acceptance:** each item has a minimal Catch2 test; error census from WP1.1 shrinks accordingly.

### WP2.3 — `QRegularExpression` shim over PCRE2 `[Opus + Fable-review]`
Implement `QRegularExpression` / `QRegularExpressionMatch` / `QRegularExpressionMatchIterator` over PCRE2. Design constraints (binding — deviations need Fable sign-off):
- **Use the 16-bit library** (`PCRE2_CODE_UNIT_WIDTH 16`) directly over `QString::utf16()`. All offsets are then UTF-16 code units, matching real QRegularExpression. No UTF-8 conversion anywhere.
- Compile with `PCRE2_UTF | PCRE2_UCP` (matches Qt's defaults). Options: `CaseInsensitiveOption`→`PCRE2_CASELESS`, `DotMatchesEverythingOption`→`PCRE2_DOTALL`, `MultilineOption`→`PCRE2_MULTILINE`.
- `globalMatch()` must replicate Qt's zero-length-match advancement (`PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED` retry, then bump by one code unit — copy the algorithm from Qt 5's `qregularexpression.cpp`).
- `namedCaptureGroups()` returns index-ordered names with empty strings for unnamed groups (the bridge at `javascript-grabber-helper.cpp:26` zips it against capture indices).
- Absent groups: `captured()` returns null QString, `capturedStart/End()` return −1.
- `escape()`: copy Qt 5 semantics. `fromWildcard`/`wildcardToRegularExpression`: port Qt 6's translation (~30 lines).
- JIT off everywhere (interpreter is plenty; avoids per-arch sljit questions).
- **Tests:** port a subset of Qt's `tst_qregularexpression`, plus a **site-pattern sweep**: script-extract every pattern string passed to `Grabber.regexMatches`/`regexToImages`/`regexToTags`/`regexToPools`/`regexToConst` in `src/sites/**/model.ts`, assert all compile, and run 3 representative ones (E-Shuushuu, DeviantArt, Danbooru tag page) against saved HTML fixtures comparing captures to expected values.
- **Fable-review focus:** offset semantics at non-BMP characters, zero-length-match loop, option defaults, behavior parity of `match()` anchoring modes actually used by call sites.
- **Acceptance:** shim suite + site-pattern sweep green on x86; re-run on `$PPC_HOST` (or log pending-manual-run).

### WP2.4 — JS engine shim (QtScript backend) `[Opus + Fable-review]`
Per the design in the analysis doc §1. Deliverables:
- `QJSValue` = subclass of `QScriptValue` adding `hasProperty()` (→ `property(name).isValid()`, prototype chain included on both sides) and `isCallable()` (→ `isFunction()`). `QJSValueIterator` = typedef of `QScriptValueIterator`. `QJSEngine` = thin wrapper over `QScriptEngine` (`newObject`, `newArray`, `newQObject`, `evaluate`, `globalObject`, variant conversions).
- `evaluate()`: on uncaught exception, return the exception value (call sites read `.isError()` and `.property("lineNumber")` — semantics confirmed in WP0.2).
- **`newQObject` ownership per call site** (enumerate all 5): `ScriptOwnership` for the GC-owned HTML element wrappers created in `javascript-html-document.cpp` / `parseHTML`; `QtOwnership` for the long-lived `Grabber` and `console` singletons in `buildJsEngine`. Getting this wrong = leak per parsed page or double-free.
- Polyfill preamble (`String.prototype.includes/startsWith/endsWith`; `Date.parse` ISO shim only if WP0.2 flagged it) loaded in `buildJsEngine()` before the helper file.
- Leave the dormant mutex/ThreadSafeEngine machinery exactly as is (commented out).
- **Tests:** extend the WP0.2 harness: all 31 models evaluate and expose their expected `apis` keys; JSON sites parse fixtures end-to-end; after WP2.3 lands, one `regexMatches` site and one `html.find()` site end-to-end.
- **Fable-review focus:** ownership table, exception paths, `hasProperty` edge semantics (present-but-undefined properties), `toVariant` round-trips of nested arrays/objects.

### WP2.5 — QuickJS backend `[Fable-tier]` — **only if the WP0.2 verdict rejected QtScript**
Same shim API, backend = Bellard's QuickJS (not quickjs-ng). The `QMetaObject`-driven QObject binder with per-wrapper finalizers is the hard part and is why this is Fable-tier. BE is proven upstream; run the QuickJS test suite on `$PPC_HOST` as routine validation, not as a gate.

---

## WP3 — `lib` + `cli` compile; CLI green on both endiannesses

### WP3.1 — Lambda/functor adapter design `[Opus]`, PMF connect conversion `[Sonnet]`
Opus first designs the adapter for the 37 lambda connects + 20 `QTimer::singleShot` lambdas: a small fixed set of concrete `QObject` adapter classes (one per distinct signature — moc4 cannot handle templated Q_OBJECT classes), in one header, with a `singleShot(msec, functor)` helper. Then Sonnet grinds the **364 PMF connects** → `SIGNAL()`/`SLOT()` macros, adding `slots:` declarations as needed.
Recipe discipline for the grind:
- Inventory first: `grep -rn "connect(.*&[A-Za-z:]*::" src/lib src/cli` → checklist; convert file-by-file; keep per-file before/after connect counts equal.
- **This conversion turns compile errors into silent runtime no-ops.** Every session in this WP must run the available binaries/tests with `QT_FATAL_WARNINGS=1` (or at minimum grep stderr for `QObject::connect:` warnings) before marking files done.
- Overloaded signals (`QComboBox::currentIndexChanged` etc.): the macro form must name the exact parameter list — flag any ambiguous case in the log rather than guessing.

### WP3.2 — OAuth `[Opus + Fable-review for OAuth1]`
- `oauth1-login.cpp` (90 lines, currently on `QOAuth1`): hand-roll RFC 5849 — HMAC-SHA1 via `QCryptographicHash` + `QMessageAuthenticationCode`-equivalent (Qt4 lacks QMAC — implement HMAC manually or via OpenSSL), RFC 3986 percent-encoding (unreserved set exactly), parameter normalization (sort by key then value), `Authorization` header form. Unit-test against RFC 5849 appendix vectors. **Fable-review focus:** encoding and normalization corner cases — errors here fail silently against live servers.
- `oauth2-login.cpp` (521 lines, mostly manual already): remove `QtNetworkAuth` residue, keep flows intact `[Opus]`.

### WP3.3 — Residual compile sweep `[Sonnet/Opus]`
Grind remaining errors in `lib` then `cli`. Mechanical fixes Sonnet; anything requiring a semantic decision → Opus; anything requiring a new shim design → escalate. Strip the 2 `RedirectPolicyAttribute` uses (manual redirect handling already exists).

### WP3.4 — Tests build + pass `[Sonnet]`
`src/lib/tests` (Catch2) against Qt4 + shims. Failures triage: shim bug vs test assumption; shim bugs route back to the owning WP's tier.

### WP3.5 — CA bundle integration `[Sonnet]`
Productionize WP0.4: bundle `cacert.pem` (add a refresh note to release checklist), install at startup via `QSslSocket::setDefaultCaCertificates` before any network use.

### WP3.6 — CLI green milestone `[Opus; Fable on-demand]`
Acceptance for the whole of WP3 — on **x86 and on `$PPC_HOST`**:
- Catch2 suite green.
- CLI downloads succeed from three representative source types: a JSON API site (Danbooru or E621), a `regexMatches` site (E-Shuushuu), an `html.find()`/lexbor site (Kemono or Gelbooru 0.2).
- No `QObject::connect` warnings in the run logs.
Endianness-divergent failures, GC/lifetime crashes → `[Fable-tier]` debugging, per the standing escalation triggers.

---

## WP4 — `gui` compiles and runs

### WP4.1 — Forms through uic4 `[Sonnet]`
Build the 47 remaining `.ui` (webview form deleted in WP1.0). Fix uic4 rejections as they surface; they should be rare (all forms are `<ui version="4.0">`).

### WP4.2 — `QKeySequenceEdit` replacement `[Opus widget, Sonnet wiring]`
~50-line `QLineEdit` subclass capturing key sequences, exposing `setKeySequence()`/`keySequence()`. Wire into `gui/src/settings/options-window.ui` via `<customwidget>` promotion for all 29 instances (mechanical `.ui` edit — the generated `ui->` member calls then compile unchanged).

### WP4.3 — gui PMF conversion `[Sonnet]`
Same recipe and verification protocol as WP3.1, over `src/gui`.

### WP4.4 — Viewer minus video `[Opus]`
Excise `gui/src/viewer/players/` (32 refs). Keep stills + animated GIF (`QMovie`). Video files: show a clear "unsupported in this build" path (and keep download-only working) — do not silently break; structure the excision so Phonon can slot in later.

### WP4.5 — Dark-mode stub + residuals `[Sonnet]`
`helpers.cpp:108` → light. Remaining gui compile errors, `QStorageInfo` guard check (`downloads-tab.cpp:979` — already version-guarded, should be free).

### WP4.6 — GUI smoke `[Opus]`
On x86 and PPC: launch, search on the three representative sources, view images, batch-download, open settings (incl. shortcuts page), close cleanly. `QT_FATAL_WARNINGS=1` run at least once per slice.

---

## WP5 — Packaging + hardening

### WP5.1 — Bundle build `[Opus]`
Add `MACOSX_BUNDLE` to CMake with the existing `src/dist/macos/Info.plist` + `grabber.icns`; reconcile `src/languages/CMakeLists.txt:26` (which already installs into `Grabber.app/.../languages`). Per-arch builds per the target matrix (ppc / i386 / x86_64) — script the assembly; do not rely on Qt4's `macdeployqt`.

### WP5.2 — Deploy fixups `[Opus]`
Bundle Qt frameworks + **Qt4 image-format plugins** (`qjpeg`, `qgif`, `qico`, `qtiff` — an image app without them shows nothing) + OpenSSL dylibs + `cacert.pem`; `install_name_tool` pass; `qt.conf`. Verify on a clean machine per slice (no MacPorts/homebrew paths leaking).

### WP5.3 — Live-site sweep `[Sonnet execute, Opus per-site fixes]`
Walk every shipped source against the live site: search + parse + one download each. Log per-site pass/fail. Per-site parse breakage → Opus; systemic breakage (many sites, one shim) → Fable.

### WP5.4 — Final hardening `[Opus + Fable-review of final state]`
Long batch-download run watching memory (JS wrapper leaks would show here), `QT_FATAL_WARNINGS` clean pass, final PPC validation of the full GUI. Fable reviews the end state: progress log, deviations, leftover risks, and whether anything postponed (video/Phonon) changed shape.

---

## Order and gating summary

```
WP0.1 ──verdict──▶ WP1.* ─▶ WP2.1/2.2 ─▶ WP2.3 ─▶ WP3.* ─▶ WP3.6 gate ─▶ WP4.* ─▶ WP5.*
WP0.2 ──verdict──▶ WP2.4 (or WP2.5) ──────────────┘
WP0.3, WP0.4 — anytime before WP3.6
```

Estimates live in `QT4_PORT_ANALYSIS.md`; if actuals drift ≥2×, stop and escalate rather than pushing on.
