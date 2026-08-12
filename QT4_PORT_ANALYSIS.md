# Grabber → Qt4 backport: analysis and plan

**Date:** 2026-08-10 (revised same day: target matrix, JS engine decision, regex shim backend)
**Baseline:** `master` @ `b06d4a5b`, version 7.13.0, currently Qt 6.6.3
**Goal:** rewrite the codebase so it builds against **Qt 4** on **macOS 10.6–10.15, including a PowerPC slice** (see Target matrix).

## Scope decisions (settled)

| Decision | Rationale |
|---|---|
| **macOS only** | Windows, Linux, Android, iOS all out of scope. Delete those code paths. |
| **arm64 not a concern** | Explicit call from the maintainer. |
| **Qt4 build already exists**, linked against **OpenSSL 1.1** | OpenSSL 3 available as a port if ever needed. Not a blocker — see "OpenSSL" below. |
| **Drop `gui-qml`** | 50 QML files on Quick Controls 2 + Material + `Qt.labs.platform`. Qt4 has only QtQuick 1. No path. |
| **Drop video playback** | `QMediaPlayer`/`QVideoWidget`/`QAudioOutput` in the viewer. Phonon exists and builds but is not a priority for an image-centric app. |
| **Drop Breakpad + `crash-reporter`** | Not worth the effort on Qt4/macOS. |
| **Prefer drop-in compat shims** over rewriting call sites | Established approach (see qjson4). Turns N-file edits into 0-file edits. |
| **Modern toolchain + deps available** | Only Qt itself is pinned to 4. Modern OpenSSL/curl/PCRE2/etc. are all fair game as dependencies. |

## Target matrix

Deployment range **10.6 → 10.15**, plus PowerPC. **10.6 runs natively on the PPC fleet** (maintainer-provided; treat it as identical to the official release — deviations are irrelevant). 10.15 dropped 32-bit, so i386 caps at 10.14.

| Slice | OS range | Notes |
|---|---|---|
| ppc | 10.6 | **big-endian**; GCC/libstdc++ toolchain |
| i386 | 10.6 – 10.14 | |
| x86_64 | 10.6 – 10.15 | |

Per-arch Qt4 builds and per-arch `.app` assembly (bundling is hand-rolled regardless — see packaging).

**Big-endian is a cross-cutting concern, not a JS-only one:**
- Qt itself, qjson4, QtScript, first-party C++: fine / proven on PPC in the Qt 4.x era.
- **lexbor** (HTML parsing behind `html.find()` sites — Kemono, E-Hentai, Gelbooru 0.2, …): plain C99 and portable in principle, but big-endian is not in its CI. Run its test suite on BE early (qemu-user suffices).
- QuickJS (Bellard's original) is **proven on big-endian** in production downstreams (yt-dlp, TUI browsers embedding it) — if the fallback triggers, a test-suite run on the target is routine hygiene, not a gating spike. quickjs-ng is less battle-tested on BE; prefer the original.
- The Phase-3 de-risking milestone must include **running the CLI on PPC** (real hardware or qemu-system-ppc), not just x86 — endianness bugs are runtime bugs, invisible to compilation.

## Codebase size

| Target | .cpp | .h | .ui | Fate |
|---|---:|---:|---:|---|
| `lib` | 235 | 176 | — | **keep** — core: sources, downloader, network, JS engine, filename engine |
| `gui` | 82 | 85 | 47 | **keep** — QtWidgets desktop app |
| `cli` | 32 | 23 | — | **keep** |
| `gui-qml` | 20 | 27 | — | **drop** (+50 `.qml`) |
| `crash-reporter` | 3 | 1 | 1 | **drop** |
| `e2e`, tests | ~10 | | — | keep tests, low priority |

~62k LOC first-party C++. **200 of 637** first-party files (excluding `gui-qml`) touch at least one Qt5+ API.

The project was Qt4 in 2011, but the architecture was rewritten since (JS site plugins, Qt6 build). **There is no revert path in git history worth using.**

---

## Objective-C++: none

All three `.mm` files in the repo are **iOS-only** and live in `gui-qml`:

```
src/gui-qml/vendor/qtstatusbar/src/statusbar_ios.mm
src/gui-qml/src/share/ios/ios-share-utils.mm
src/gui-qml/src/notifications/ios/ios-notification-utils.mm
```

In `lib`/`gui`/`cli`/`crash-reporter` there are **0** `.mm`/`.m` files and **0** references to Cocoa, AppKit, Foundation, CoreFoundation, `NSApplication`, `NSUserDefaults`, `NSWorkspace`, `CFBundle`, or `objc/`. CMake links no frameworks and enables no `OBJCXX`.

**Nothing to port, nothing to special-case in the build.**

Surviving macOS-specific code is pure Qt and compiles on Qt4 unchanged:
- `lib/src/functions.h:29` — `FILESIZE_MULTIPLIER 1000` define.
- `gui/src/helpers.cpp:58` — Finder reveal via `QProcess` + `/usr/bin/osascript`.

### The one place you might *add* a macOS `.mm`

`gui/src/helpers.cpp:108`:

```cpp
const bool isDarkColorScheme = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
```

`QStyleHints::colorScheme()` is **Qt 6.5**. Qt4 has no dark-mode query. Either stub to light (zero cost, **recommended first**), or write ~15 lines of ObjC++ reading `AppleInterfaceStyle` from `NSUserDefaults`. That would be the project's only `.mm`, needing `enable_language(OBJCXX)` and `-framework Foundation` on that single file.

---

## Solved / non-issues

| Item | Resolution |
|---|---|
| **Qt JSON** (39 + 10 files) | [qjson4](https://github.com/eteran/qjson4) drop-in. Rename headers (`QJsonParser` → `QJsonParser.h`), link the lib. ~2–3 days of glue. **Verify** `QJsonValue::fromVariant`/`toVariant` exist in the backport (6 + 9 call sites). |
| **`QMimeDatabase`** | **Not needed.** Sole use is `gui-qml/src/main-screen.cpp:109`. qtmimetypes unnecessary. |
| **OpenSSL** | **Non-issue for app code.** Zero direct OpenSSL calls first-party; `find_package(OpenSSL REQUIRED)` in `src/CMakeLists.txt` only links it. Entirely a Qt-level concern, already handled (Qt4 + OpenSSL 1.1). |
| **`QOperatingSystemVersion`, `QJniObject`** | `gui-qml`-only. Gone with the target. |
| **`.ui` forms** | All **48** are `<ui version="4.0">`. `uic4` should consume them nearly as-is. Two exceptions below. |
| **`lexbor`** | Plain C, Qt-independent. |
| **Qt4-native already** | QtConcurrent, `QSharedPointer` (4.5), `QScopedPointer` (4.6), `QElapsedTimer` (4.7), QSettings, QtSql, `QSignalSpy`, `QHttpMultiPart` (4.8). |
| **`QCommandLineParser`** | Vendored fallback already present at `cli/vendor/qcommandlinecommandparser`. |
| **`QStorageInfo`** | Sole use (`gui/src/tabs/downloads-tab.cpp:979`) is already `#if QT_VERSION >= 5.4` guarded. Free. |
| **Manual redirects** | Code already handles redirects by hand (`RedirectionTargetAttribute`), so Qt4's lack of redirect policies costs nothing. Only 2 uses of `RedirectPolicyAttribute` to strip. |

---

## Remaining work

### Tier 1 — real engineering

#### 1. `QJSEngine` → site plugin engine  *(critical path — decision revised after corpus verification)*

The C++ API surface is shallow. Total distinct QJS\* calls codebase-wide:

```
49 hasProperty      17 newObject       9 toVariant      5 newQObject
18 QJSValueIterator 16 isError         9 isArray        4 newArray
                                       6 fromVariant    1 isCallable
```

~130 call sites, 10 methods. Entry point is `buildJsEngine()` in `lib/src/js-helpers.cpp:13`; bridges live in `lib/src/models/api/`.

**Corpus facts** (verified against `src/sites`: 31 `model.ts` + `helper.ts` + downloaders, tsc 5.4, `target: es5`):

- **Models are evaluated as plain scripts, not modules.** `javascript-source-engine.cpp:47` wraps each file in an IIFE and string-replaces `"export var source = "` → `"return "`. The `module: es6` tsconfig setting only ever produces that one `export` line. No ES-module support needed from the engine.
- **All heavy regexes run in C++, not the engine.** Site patterns (named groups, lazy quantifiers) are strings passed to `Grabber.regexMatches` → `QRegularExpression` (`javascript-grabber-helper.cpp:25`). In-engine regex literals are ES3-simple. See §2 — this moves the named-group problem to the regex shim.
- **Language requirement is ES5 + JSON + three polyfillable stragglers.** 22 of 31 models use `JSON.*`; `helper.ts` uses `JSON`, `Object.keys`, `Array.isArray`, `reduce`. Beyond ES5: 3 calls to ES2015 `String.prototype.includes` (Nijie ×2, Slushe ×1 — reached through `any`-typed values, so tsc's es5 lib check couldn't flag them), and `Date.parse` of ISO-8601-with-offset strings (E621). No `.bind`, no accessors, no `Promise`/`Map`/`Set`/`Symbol`, no async outside `test-utils.ts`.
- **The engine is single-threaded in practice.** One global engine (`javascript-source-engine.cpp:192`), and every `QMutexLocker` in `javascript-api.cpp` is commented out, as is the `QtConcurrent` parse path in `page-api.cpp:214`. All JS runs on the main thread; thread-safety machinery is dormant.
- **The QObject bridge is bigger than "5 newQObject calls" suggests.** `parseHTML`/`find()` (`javascript-html-document.h`) wrap every lexbor element in a QObject with `Q_INVOKABLE` methods *returning `QJSValue`*, created per-call in hot parse paths and owned by the GC.
- `SourceUpdater` is vestigial (broken since the XML→JS switch, `source-updater.cpp:32`) — no runtime script inflow; newer upstream scripts only arrive when rebasing the fork.

**Recommendation: QtScript first, QuickJS as fallback** (reverses the earlier QuickJS-first call):

- Qt 4.8's QtScript is JSC at WebKit r60726 (June 2010). That snapshot has `JSON`, `Object.keys`, `Array.isArray`, `Object.defineProperty`, the Array extras, `String.trim`, `Date.toISOString`. It lacks `Function.prototype.bind` (unused by the corpus), strict-mode semantics (`"use strict"` is an ignored expression statement — harmless), and ES2015 string methods (3 uses → ~10-line polyfill preamble loaded before `helper.js`).
- **The shim is a fraction of the QuickJS one.** The APIs are siblings: `QJSValue` ⇒ subclass of `QScriptValue` adding `hasProperty()` (49 sites) and `isCallable()`→`isFunction()`; `QJSValueIterator` ⇒ typedef of `QScriptValueIterator` (identical API); `QJSEngine` ⇒ thin wrapper over `QScriptEngine`. ~300 lines.
- **The QObject bridge comes for free.** QtScript's native `newQObject` binds `Q_INVOKABLE`s, including ones returning `QScriptValue` (= shim `QJSValue`). Under QuickJS this is the expensive part: a hand-written `QMetaObject`-driven binder plus per-object finalizers for the GC-owned HTML element wrappers — realistically 1–1.5k lines and the riskiest code in the port.
- **PPC/big-endian is a wash, not a tiebreak.** QtScript shipped on PPC Macs throughout Qt 4.5–4.7; QuickJS (Bellard's) is proven on BE via production downstreams (yt-dlp, TUI browsers). The recommendation rests on shim size and the free QObject bridge, not endianness. (If choosing a QuickJS build: prefer the original over quickjs-ng, which is less battle-tested on BE.)
- **Ownership caveat (the one real behavioral trap):** `QScriptEngine::newQObject` defaults to `QtOwnership`; Qt6's `QJSEngine` gives parentless QObjects to the GC. The HTML element wrappers rely on GC cleanup — the shim's `newQObject` must pass `ScriptOwnership` for those (one reviewable place), or they leak per parsed page.
- **Fallback trigger:** if spike 2 shows r60726-JSC failing the corpus (JSON round-trip, ISO `Date.parse` with offset+milliseconds, enumeration of `regexMatches` result objects), swap the same shim's backend to QuickJS — call sites don't change, and BE is already de-risked. The fallback is cheap insurance, not a cliff.

Estimate: **3–5 days** (QtScript path) including polyfills and running the site specs through the engine; **1–2 weeks** if the QuickJS fallback triggers.

#### 2. `QRegularExpression` → **PCRE2-backed shim**  *(31 files — QRegExp backend is dead on arrival)*

The earlier "no lookbehind, named captures, or `\K` anywhere" audit covered only **C++ pattern literals**. The dominant regex consumer is data-driven: `Grabber.regexMatches` (`javascript-grabber-helper.cpp:25`) compiles **site-script-supplied patterns** with `DotMatchesEverythingOption` and reads `namedCaptureGroups()` — and the site corpus leans hard on `(?<name>…)` named groups (E-Shuushuu, DeviantArt, Danbooru, Nijie, Hentai Cosplays, …) and lazy quantifiers (`.+?` throughout; also first-party, e.g. `filename.cpp:335` `%(.+?)%`).

`QRegExp` can express none of that: no named groups, no per-quantifier laziness (only global `setMinimal()`), no dotall option, no `namedCaptureGroups()` equivalent.

**Fix:** implement the `QRegularExpression`/`QRegularExpressionMatch`/`QRegularExpressionMatchIterator` API over **PCRE2** (plain C, endian-clean, modern dep — permitted). Real `QRegularExpression` is itself a PCRE2 wrapper, so semantics match by construction, and the "QRegExp is greedier — silent behavior changes" risk from the earlier plan disappears entirely. Measured API surface is ~20 members (`match` 29, `captured` 32, `hasMatch` 16, `globalMatch` 6, `escape` 6, `fromWildcard`/`wildcardToRegularExpression` 5 (Qt6 APIs — hand-translate the wildcard syntax, ~30 lines), `namedCaptureGroups` 1, …). ~400–600 lines plus tests.

Estimate: **~1 week** unchanged, but regression risk is now sharply lower — the tag/filename engine testing becomes confirmation rather than bug-hunting.

#### 3. `QtNetworkAuth` → hand-rolled OAuth  *(4 files)*

Affects Mastodon, Twitter, Sankaku, Tumblr, Pixiv, DeviantArt.
- `lib/src/login/oauth2-login.cpp` (521 lines) — already mostly manual, modest work.
- `lib/src/login/oauth1-login.cpp` (90 lines) — leans on `QOAuth1`, needs real rewrite. HMAC-SHA1 signing available via Qt4 `QCryptographicHash`.

Estimate: **~1 week**.

#### 3b. Ship a CA bundle  *(small but mandatory)*

System trust stores on 10.5–10.11 are stale: no ISRG Root X1 (Let's Encrypt), missing modern GTS/DigiCert roots. Most target sites will fail certificate verification even though the TLS handshake itself is fine (Qt 4.8 + OpenSSL 1.1 negotiates TLS 1.2, and 4.8 sends SNI). Bundle curl's `cacert.pem` into `Resources/` and install it at startup via `QSslSocket::setDefaultCaCertificates`. Refresh the bundle with each release.

Estimate: **~½ day**. Verify with a bare Qt4 QNAM GET against a Let's Encrypt site from the oldest target box — do this in Phase 1, not Phase 5.

### Tier 2 — bulk, mechanical, cannot be shimmed

#### 4. Signal/slot syntax  *(largest single line item)*

**364 PMF connects** (`&Class::signal`) → `SIGNAL()`/`SLOT()` macros. Of those, **37 connect to lambdas**, plus **20** `QTimer::singleShot` lambdas. 89 old-style connects already exist and are fine.

This **cannot be shimmed** — Qt4 has no way to map a member-function pointer back to a signal index. Requires:
- mechanical rewrite to string macros,
- declaring every target as `slots:` in its header,
- a functor-adapter `QObject` for the lambda cases (single-signature adapters).

**Danger:** PMF→macro conversion loses compile-time checking. Mistakes become **silent runtime no-ops**, not build errors. Verify with runtime warnings enabled (`QT_FATAL_WARNINGS`) and exercise every path.

Estimate: **1.5–2 weeks**, expect debugging.

#### 5. `qt4compat.h` — everything else

One force-included header covers:

| API | files | Qt4 replacement |
|---|---:|---|
| `QStringLiteral` | 83 | macro → `QLatin1String`/`QString::fromUtf8` |
| `QUrlQuery` | 7 | `QUrl::queryItems`/`addQueryItem` |
| `QStandardPaths` | 4 | `QDesktopServices::storageLocation` |
| `QScreen` | 2 | `QDesktopWidget` |
| `QTimeZone` | 2 | manual offset (`meta-filter.cpp`, `filename-execution-visitor.cpp:212`) |
| `QRandomGenerator` | 2 | `qrand`/`qsrand` |
| `QGuiApplication` | 1 | `QApplication` |
| `QSaveFile` | 1 | temp-file + rename (`lib/src/utils/file-utils.cpp:92`) |
| `QCollator` | 1 | natural-sort helper (`lib/src/filename/filename.cpp:210`, numeric mode) |
| `QCryptographicHash::Sha256` | 1 | Qt4 has Md4/Md5/Sha1 only — vendor a SHA-256 or use OpenSSL |
| `QStyleHints::colorScheme` | 1 | stub to light (see ObjC++ section) |

Estimate: **3–5 days**.

#### 6. Two `.ui` widgets that are *not* Qt4-compatible

Despite all 48 forms being `version="4.0"`:

- **`QKeySequenceEdit`** (Qt **5.2**) — **29 instances** in `gui/src/settings/options-window.ui` (the shortcuts page). Zero `.cpp` references; used only via generated `ui->` members calling `setKeySequence()`/`keySequence()`. Fix: a ~50-line `QLineEdit` subclass capturing key sequences, promoted via `<customwidget>`. Tractable but must not be missed.
- **`QWebEngineView`** — only in `gui/src/sources/webview-window.ui`. WebEngine is already force-disabled (`if(FALSE AND ...)` in both `lib/` and `gui/` CMakeLists, with `listFilterRegex(SOURCES "webview-window")`), but the `FORMS` glob still picks up the `.ui`. Fix: **delete the `.ui`** along with the sources.

Existing custom widgets (`QClosableTabWidget`, `ToggleColumnsTableView`, `VerticalScrollArea`) are first-party and portable.

#### 7. Build system + macOS packaging

- `qt_add_executable` → `add_executable`; `find_package(Qt6 …)` → `FindQt4` (deprecated but still shipped; `AUTOMOC`/`AUTOUIC`/`AUTORCC` do work with Qt4).
- `qt_create_translation`/`qt_add_translation` → `qt4_create_translation`/`qt4_add_translation`.
- Delete `gui-qml`, `crash-reporter`, Android blocks, Windows blocks (`gui/vendor/winextras`, `lib/src/windows-file-property.*`, `windows-url-protocol.*`), Breakpad.

**Packaging is thinner than expected.** `src/dist/macos/` contains only an `Info.plist` with a single `CFBundleIconFile` key, plus `grabber.icns`. CMake has **no** `MACOSX_BUNDLE`, no plist template, no bundle target — `build-mac.sh` hand-assembles the `.app` by copying `dist/macos/*` into `Contents/`. Meanwhile `src/languages/CMakeLists.txt:26` already installs into `Grabber.app/Contents/Resources/languages`, assuming a bundle CMake never creates.

So bundling is being written fresh regardless of Qt version. The Qt4-specific pain: its `macdeployqt` is primitive — expect to fix framework paths and `@rpath` by hand.

Estimate: **4–6 days**.

---

## Effort summary

| Item | Estimate |
|---|---|
| JS engine (QtScript subclass shim + polyfills + site specs passing) | 3–5 d (1–2 wk if QuickJS fallback) |
| PMF connects + lambda adapters | 1.5–2 wk |
| `QRegularExpression` shim (PCRE2-backed) + regression testing | 1 wk |
| OAuth1/OAuth2 rewrite | 1 wk |
| CA bundle | ½ d |
| qjson4 integration | 2–3 d |
| `qt4compat.h` misc | 3–5 d |
| `QKeySequenceEdit` custom widget | 1 d |
| CMake rework, macOS bundling (×3 arch slices), deleting dropped targets | 5–7 d |
| Integration + debugging (incl. a PPC/BE validation pass) | 2–3 wk |
| **Total (Widgets GUI)** | **~7–10 weeks** |
| **CLI only** (`lib` + `cli`) | **~4–5 weeks** |

---

## Unquantified risk

**`moc` 4 against C++11/14 headers.** The codebase has **453** `override`, **765** `nullptr`, **895** `auto`, **62** lambda captures, 13 `constexpr`, and lambdas inside `Q_OBJECT` classes. Qt4's `moc` predates all of it and chokes on constructs Qt5's handles fine. This cannot be estimated without trying, and it touches all 176 `lib` headers plus 85 in `gui`.

Modern compilers are available, so C++11/14 *language* support is fine — the risk is confined to `moc` and to Qt4 headers under a modern clang.

---

## Plan

### Phase 0 — spikes (1 day, do these first)

Both gate the estimate above. **Do not start Phase 1 before these land.**

1. **`moc4` sweep.** Run `moc` from the Qt4 install over every header in `src/lib/src/` and `src/gui/src/`. Count and classify failures. This is the number that decides whether ~7–10 weeks holds.
2. **JS engine spike (QtScript checklist).** Against a bare `QScriptEngine` from the existing Qt4 build: `JSON.parse`/`stringify` round-trip on a real Danbooru API response; `Object.keys`; `Array.isArray`; `Object.defineProperty`; `Date.parse("2024-01-15T05:00:00.000-04:00")` (the E621 format — old JSC's ISO parser had gaps around offset+milliseconds); property enumeration of objects shaped like `regexMatches` results. Then evaluate compiled `helper.js` (with the `includes` polyfill preamble) plus 2–3 `model.js` end-to-end (Danbooru, E621, one `html.find()` site). Pass → QtScript + subclass shim. Fail → QuickJS fallback (BE-proven in the wild; run its test suite on the PPC box during Phase 3 as routine validation).
3. **lexbor on big-endian.** Build lexbor and run its test suite under qemu-user (s390x or ppc). Cheap, and it gates every `html.find()` site on the PPC slice.

### Phase 1 — make it configure (2–3 days)

Strip to a Qt4-shaped tree before touching C++: delete `gui-qml`, `crash-reporter`, Android/Windows/Breakpad blocks and `webview-window.*`; convert CMake to `FindQt4`. Target: `cmake` configures, compilation still fails.

### Phase 2 — shims (1–2 weeks)

Land the drop-ins so the bulk of files never get edited:
`qjson4` → `qt4compat.h` → `QRegularExpression` wrapper → JS engine shim (per spike 2).

### Phase 3 — `lib` compiles (2–3 weeks)

Grind `lib` to a clean build: PMF connects, OAuth rewrite, residual API fixes. `lib` + `cli` first — that yields a **testable CLI** and validates the whole site-plugin stack without any GUI work.

### Phase 4 — `gui` compiles (2–3 weeks)

Forms, `QKeySequenceEdit` widget, remaining connects, viewer minus video.

### Phase 5 — bundle + harden (1–1.5 weeks)

`.app` assembly per arch slice, `macdeployqt` fixups, `@rpath`, run the Catch2 suites, exercise every source plugin against live sites. (TLS + CA bundle already verified in Phase 1 per §3b.)

**Suggested order note:** Phases 3 and 4 both depend on Phase 2. Getting the CLI green at the end of Phase 3 — **on x86 and on PPC** — is the key de-risking milestone: it proves the JS engine, JSON, regex, lexbor, and network stacks work on both endiannesses before any GUI effort is spent.

---

## Appendix: key file references

| Concern | Path |
|---|---|
| JS engine entry point | `src/lib/src/js-helpers.cpp:13` (`buildJsEngine`) |
| JS bridges | `src/lib/src/models/api/` (`javascript-api.cpp` 775 lines) |
| Site-regex bridge (named groups → PCRE2 shim) | `src/lib/src/models/api/javascript-grabber-helper.cpp:25` |
| Model eval wrap hack (`export var source` → `return`) | `src/lib/src/models/javascript-source-engine.cpp:47` |
| Global JS engine + dormant mutex | `src/lib/src/models/javascript-source-engine.cpp:192` |
| HTML element bridge (GC-owned QObject wrappers) | `src/lib/src/models/api/javascript-html-document.h` |
| Source engine | `src/lib/src/models/javascript-source-engine.cpp` (224 lines) |
| OAuth | `src/lib/src/login/oauth1-login.cpp`, `oauth2-login.cpp` |
| Wildcard regex (Qt6 API) | `src/lib/src/models/filtering/tag-filter-list.cpp:9,25` |
| Dark mode (Qt 6.5 API) | `src/gui/src/helpers.cpp:108` |
| macOS Finder reveal | `src/gui/src/helpers.cpp:58` |
| `QKeySequenceEdit` × 29 | `src/gui/src/settings/options-window.ui` |
| WebEngine form to delete | `src/gui/src/sources/webview-window.ui` |
| Bundle assets | `src/dist/macos/` (Info.plist + grabber.icns only) |
| Bundle install assumption | `src/languages/CMakeLists.txt:26` |
| Video to excise | `src/gui/src/viewer/players/` (32 refs) |
