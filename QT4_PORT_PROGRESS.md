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

---

## 2026-08-11 — WP0.2: QtScript spike

**Status:** done (Sonnet-tier run complete; Fable-tier verdict on QtScript vs. QuickJS still outstanding — see below).

**Toolchain:** same approach as WP0.1 — no `$QT4_PREFIX` in this environment, so pulled `libqt4-dev` (headers), `libqtcore4`/`libqt4-script` (runtime), and `qt4-qmake` (4.8.7) from `old-releases.ubuntu.com` and compiled/linked directly (no `moc` step needed — the harness declares no `QObject` types). The maintainer confirmed they already have working Qt4 builds on both x86 and PPC; this session's run is x86_64 Linux only. See "What's still open" below.

**Harness:** `src/e2e/qt4-spike/` (`qt4-spike.pro`, `main.cpp`, `fixtures/*.json` — real Danbooru/E621 API responses fetched this session, `?limit=20`). Build:
```
cd src/sites && npm install && npm run build
cd ../e2e/qt4-spike && $QT4_PREFIX/bin/qmake qt4-spike.pro && make
./qt4-spike-runner /path/to/imgbrd-grabber
```

**Result against the site sources as they stood at the start of this session (before the fixes below landed): 4/8 checks failed** — but not diffusely. Full pass/fail table:

| # | Check | Result |
|---|---|---|
| 1 | JSON.parse/stringify round-trip (Danbooru fixture) | PASS |
| 2 | Object.keys / Array.isArray / Object.defineProperty / getters | PASS |
| 3 | Date.parse ISO+offset+ms (E621 format) | **FAIL** — returns NaN |
| 4 | Uncaught exception → `.property("lineNumber")` | PASS |
| 5 | `"use strict"` prologue tolerated | PASS |
| 6 | Compiled `helper.js` loads cleanly | **FAIL** — SyntaxError |
| 7 | Danbooru end-to-end (`apis.json.search.parse`) | **FAIL** — SyntaxError |
| 7 | E621 end-to-end (`apis.json.search.parse`) | **FAIL** — SyntaxError |

All four failures trace back to exactly **three root causes**, isolated by bisection (see below), all "known cheap fix" category — none indicate QtScript itself is structurally broken:

1. **Date.parse gap on ISO+offset+ms (item 3):** exactly what the WP flagged. `Date.parse("2024-01-15T05:00:00.000-04:00")` → `NaN` (expected epoch ms `1705309200000`, verified independently in Python). Non-fatal at runtime — `Math.floor(NaN/1000)` in E621's `parseImage` just yields a `NaN` field, doesn't throw — but does need the anticipated ISO shim. **This is the one item WP0.2 pre-approved as not triggering the QuickJS fallback.**

2. **Reserved word as dot-accessed property, blocking all of `helper.js` (items 6 and, transitively, 7):** `metas[key].default` at `src/sites/helper.ts` (compiles to `helper.js:263-264`, inside `Grabber.parseSearchQuery`). Qt4's QtScript engine (old JSC-derived) rejects ES3-reserved words used via dot-notation `MemberExpression` — ES5 explicitly relaxed this, this engine doesn't implement the relaxation. Confirmed both the general rule (`obj.default` fails, `obj["default"]` works, minimal repro) and that this specific construct is the one and only instance of this pattern anywhere in the compiled site tree (grep swept all of `src/sites/**/*.js`). **Because QtScript parses `helper.js` as a single script, this one occurrence throws a `SyntaxError` for the entire file — every `Grabber.*` pure-JS helper (`mapFields`, `regexToImages`, `pageUrl`, etc.) becomes unavailable for every site**, not just `parseSearchQuery`. This is the actual reason items 6 and 7 both failed before any model-specific issue was even reached.

3. **Reserved word as unquoted object-literal key (item 7, both sites, and pervasively elsewhere):** `tagFormat: { case: "lower" }` (and `default: ...` for a few sites' option configs). Same underlying restriction, the other syntactic position ES5 relaxed (unquoted `IdentifierName` property definitions). Confirmed via minimal repro (`{ default: "x" }` fails, `{ "default": "x" }` works) and swept the full compiled site tree:

   ```
   == unquoted reserved-word object-literal keys (23 occurrences, 19 files) ==
   Anime pictures/model.js:119, Booru.io/model.js:26, Danbooru (2.0)/model.js:31,
   Danbooru/model.js:34, E-Shuushuu/model.js:23, E621/model.js:62,
   FurAffinity/model.js:4, Gelbooru (0.1)/model.js:13, Gelbooru (0.2)/model.js:14,
   Hentai Cosplays/model.js:22, Moebooru/model.js:12, NHentai/model.js:41,
   Newgrounds Art/model.js:37, Nijie/model.js:30, Philomena/model.js:89,
   Pixiv/model.js:24, Rule34.us Gelbooru/model.js:18, Sankaku/model.js:28,
   Shimmie/model.js:129, Twitter/model.js:102, Twitter/model.js:106,
   Zerochan/model.js:29, Zerochan/model.js:37
   ```
   Reproducible any time via `src/e2e/qt4-spike/reserved-word-sweep.sh` (also greps the dot-access pattern from #2, in case new instances are introduced later).

**#2 and #3 are now fixed and committed** (maintainer's call: land them now, flag for Fable review, trivial to revert if that review disagrees). Changes:
- `src/sites/helper.ts`: `metas[key].default` → `metas[key]["default"]` (both occurrences, in `Grabber.parseSearchQuery`).
- 19 `src/sites/*/model.ts` files, 22 occurrences total: unquoted `case:`/`default:` object-literal keys → quoted (`"case":`/`"default":`). Exact list (file:line, .ts source): `Anime pictures/model.ts:118`, `Booru.io/model.ts:30`, `Danbooru (2.0)/model.ts:36`, `Danbooru/model.ts:38`, `E-Shuushuu/model.ts:29`, `E621/model.ts:67`, `FurAffinity/model.ts:4`, `Gelbooru (0.1)/model.ts:15`, `Gelbooru (0.2)/model.ts:17`, `Hentai Cosplays/model.ts:24`, `Moebooru/model.ts:14`, `NHentai/model.ts:46`, `Newgrounds Art/model.ts:41`, `Nijie/model.ts:32`, `Philomena/model.ts:86`, `Pixiv/model.ts:16`, `Rule34.us Gelbooru/model.ts:21`, `Sankaku/model.ts:36`, `Shimmie/model.ts:144`, `Twitter/model.ts:104`, `Twitter/model.ts:108`, `Zerochan/model.ts:33`, `Zerochan/model.ts:42`.
- **Deliberately not touched:** `types.d.ts:534` (`case: "lower" | ... ;` inside the `ITagNameFormat`-style interface declaration) — that's a `PropertySignature` in a type, erased entirely at compile time, never reaches `helper.js`/`model.js`, not a QtScript-runtime issue at all.
- Verified after the fix: `tsc -p tsconfig.json` clean, `npm test` still 58/58 passing (unaffected — quoted vs. unquoted object keys are semantically identical, safe under the current Qt6/JS-engine build too), `reserved-word-sweep.sh` now empty, and the qt4-spike harness now shows **7/8 passing against the real committed sources** (only item 3, Date.parse, remains — that one's a QJSEngine-shim-side fix for WP2.4, not a site-source fix).

**⚑ Flagged for `[Fable-review]`** — not because the change is judged risky (it's a no-op under any ES5+ engine, confirmed via the full test suite), but because it's a source-code change made opportunistically inside an investigative WP rather than through a purpose-built WP with its own review gate. Review focus: confirm no other reserved-word-as-property pattern was missed (the sweep script covers `.ts` sources but only checks *this specific* codebase snapshot — new sites added later need to re-run it), and confirm the `types.d.ts:534` exclusion reasoning above is correct.

**What the next session needs to know:**
- **Fable-tier verdict is still open**, per the plan: QtScript vs. QuickJS fallback. My read: none of the three findings look structural — JSON round-trips fine, getters/Object.keys/defineProperty all work, exception objects are fully usable, and the two reserved-word issues (now fixed) were mechanical, greppable, one-line-per-site changes. This matches the plan's "known cheap fixes... do NOT trigger the fallback" bucket, but the reserved-word category wasn't literally pre-listed there, so flagging explicitly for Fable to bless rather than assuming it.
- The Date.parse shim (cause #1) is **not** written yet — that's WP2.4's job (`buildJsEngine()`'s polyfill preamble), not this WP's.
- **Not yet confirmed on PPC or the maintainer's x86 Qt4 build** — only run here on Linux x86_64. Nothing in these findings is endianness-sensitive (pure parser/JSON/Date semantics), so it should reproduce identically, but that's an assumption pending an actual run. The harness has zero non-Qt dependencies (`$QT4_PREFIX/bin/qmake qt4-spike.pro && make`), so this should be a quick confirmation.
- Fixture data (`fixtures/*.json`) is committed and dated in the README — will drift from what the live APIs return over time; that's fine for this harness's purpose (structural JS behavior, not data freshness) but don't mistake it for a live-site check (that's WP5.3).

---

## 2026-08-12 — WP0 verdicts (Fable-tier) + maintainer go-ahead

**Status:** verdicts issued; WP1+ unblocked.

**WP0.1 verdict — moc risk closed, estimate holds.** 131/131 Q_OBJECT headers pass moc 4.8.7 with zero stderr; spot-checks (non-trivial output, `override`-bearing signal/slot declarations tolerated, no `enum class`, no templated Q_OBJECT, no in-class lambdas in the swept population) rule out a silent false pass. No mitigation policy is needed — there is nothing to mitigate. The "unquantified risk" line item in `QT4_PORT_ANALYSIS.md` is now quantified at zero; the 7–10 week (GUI) / 4–5 week (CLI) estimates stand without a moc surcharge.

**WP0.2 verdict — QtScript accepted; QuickJS fallback (WP2.5) will not be built.** The failure profile is exactly the "known cheap fixes" bucket: JSON round-trip, enumeration, `defineProperty`, getters, and error-object introspection all work on the r60726 JSC snapshot; the two reserved-word syntax gaps were mechanical source fixes (landed, reviewed below); `Date.parse` ISO gap gets the anticipated preamble shim in WP2.4. Nothing structural. WP2.4 proceeds on the QtScript backend.

**Fable-review of `dc9f837d` (reserved-word fixes) — pass.** Re-ran `src/e2e/qt4-spike/reserved-word-sweep.sh` this session: both censuses empty. The `types.d.ts:534` exclusion is correct — `case:` there is a `PropertySignature` inside `interface ITagFormat`, erased at compile time, never present in emitted JS. Standing note for future site additions: re-run the sweep script whenever `src/sites/**/*.ts` changes; consider wiring it into `npm test` later (not done now to keep diffs minimal).

**Maintainer direction (2026-08-12):** first target is a MacPorts build on 10.15 (cmake + qt4 PortGroups, Portfile modeled on macos-powerpc's converseen). Deliverable from this side: a patch series on top of `master` plus non-standard configure args. **No local Qt4 builds in this environment** — all build/run verification happens on the maintainer's machines. Consequence: WP acceptance criteria that require compiling/running against Qt4 are re-scoped to "statically complete, pending maintainer build"; the first maintainer build log stands in for WP1.1's error census.

**WP0.3 (lexbor BE) / WP0.4 (TLS+CA):** remain open, maintainer-hardware-bound, non-gating until WP3.6. The 10.15 build exercises WP0.4's x86_64 path implicitly.

---

## 2026-08-12 — WP3.1: connect conversion, lib + cli (adapters + PMF→macros)

**Status:** done for `lib` + `cli` scope (statically complete, pending maintainer build, per the 2026-08-12 re-scope). Started in a prior session that died mid-grind (two half-applied edits recovered from `.tmp` files); completed this session.

**Adapter layer (`src/lib/src/functor-slot.{h,cpp}`, new):** one concrete `QObject` adapter class per lambda-slot signature (moc4 can't do templated `Q_OBJECT`), all defined in the `.cpp` (a header-defined `Q_OBJECT` would be moc'd into every including target and collide at static link). 11 signatures + `singleShotFunctor(msec, context, fn)`. Helpers parent the adapter to a context object, reproducing Qt5 context-lifetime semantics; call sites with no context pass the sender. `moc` 4.8.7 accepts the file (checked directly, same `.deb` toolchain trick as WP0.1).

**Conversion:** all PMF/lambda connects in `src/lib` + `src/cli` are now macro/functor form — ~60 PMF sites via tool (below), 6 lambda sites by hand (`commands.cpp` ×2, `downloader.cpp`, `cli-command.cpp`, `search-images-cli-command.cpp`, `site-add-cli-command.cpp`, `source-registry-add-cli-command.cpp`). Four members needed new `slots:` declarations: `CliCommand::run` (pure virtual slot is fine for moc), `Site::loadConfig`, `CustomNetworkAccessManager::sslErrorHandler`; `Login::loggedIn`→`Site::loginFinished` etc. were already slots (Qt4 heritage). Per-file before/after connect-site counts verified equal across all 60 changed `.cpp` (script comparison vs HEAD, 0 mismatches).

**Deliberately left unconverted:**
- `oauth1-login.cpp` (all), `oauth2-login.cpp:196/254/258/259` — QtNetworkAuth flow connects, **WP3.2's** job; converting them now would just churn code WP3.2 rewrites.
- `network-reply.cpp:138` `&QNetworkReply::redirected` — signal doesn't exist in Qt4 (5.6+). Left in PMF form **on purpose** as a compile-time tripwire for **WP3.3** (which strips `RedirectPolicyAttribute` and wires the existing manual redirect handling). A string-based form would compile and silently no-op — worse.

**Queued-connection metatypes (`src/lib/src/metatypes.{h,cpp}`, new):** Qt4 string-based `Qt::QueuedConnection` marshals *all* signal args by type name at connect time and fails the whole connect if one is unregistered — Qt5+ PMF did this registration automatically, so the six queued `QEventLoop::quit` / `loginFinished` sites would all silently die. `registerMetaTypes()` registers `Site*`, `Site::LoginResult`, `Page*`, `TagApiBase*`, `TagApiBase::LoadResult`, `QSharedPointer<Image>`, `QList<ImageSaveResult>` (+ `Image::LoadTagsResult`, `PageApi::LoadResult` as thread-hop insurance). Wired into cli `main()`; **gui `main()` still needs the call in WP4.3** (its existing `qRegisterMetaType<PageApi::LoadResult>("LoadResult")` under that unqualified name is legacy and should be revisited then).

**CLI parser:** `src/cli/vendor/qcommandlineparser/` (new) — Qt 5.5.1 `QCommandLineParser`/`QCommandLineOption` backported to Qt4 (changes listed in its `VENDOR-NOTES.md`); the pre-existing `qcommandlinecommandparser` extends it and got its Qt6-isms (u'' literals, `_L1`, `qsizetype`, `sliced`, `midRef`, `flags()`) replaced. `src/cli/CMakeLists.txt` now adds the vendor dir to the include path so `#include <QCommandLineParser>` resolves.

**Tooling (`src/e2e/qt4-spike/connect-tool.py`, new):** parses `signals:`/`slots:` sections of all project headers **plus real Qt 4.8.7 headers** (`libqt4-dev` `.deb` from `old-releases.ubuntu.com`, same WP0 trick) into a signature table, then (a) `convert`: rewrites PMF connects to macro form with signatures taken from the declarations — so generated strings match moc by construction — refusing anything unresolved; (b) `check`: verifies every `SIGNAL(...)`/`SLOT(...)` string in the tree has a matching declaration (handles moc's default-arg clones, `Q_MOC_RUN`-hidden private signals, signal→signal chains). **`check` is currently clean over lib+cli+gui (0 unresolved).** This is the static stand-in for the plan's `QT_FATAL_WARNINGS=1` runtime protocol, which needs maintainer hardware; **WP3.6 must still grep run logs for `QObject::connect:` warnings.** Re-run `check` after any WP4.3 gui conversion work.

**Two real bugs found by the checker:**
1. `page-api.h:74` declared `finishedLoading(PageApi*, LoadResult)` with the enum **unqualified**, while the (previous session's) `page.cpp` connect strings say `PageApi::LoadResult`. Qt4 matches signatures by normalized *string*, so every page load would have silently no-op'd. Header now says `PageApi::LoadResult` (moc records what's written; no-op under Qt6). This is the class of bug the plan's "silent runtime no-op" warning is about — it survived a session of careful manual conversion and was caught only by the declaration sweep.
2. `oauth2-login.cpp:493` armed the token-refresh timer with `SIGNAL(basicRefresh())` — but `basicRefresh` is a protected **slot** (oauth2-login.h:35). String lookup fails under *any* Qt version: the pre-expiry OAuth2 refresh has never fired upstream (token just expires and the next request re-auths). Fixed to `SLOT(...)`, committed separately for upstream cherry-pick, **⚑ flagged `[Fable-review]`** per the standing spike-fix policy.

**gui head start (separate commit, WP4.3 territory):** the interrupted session also converted 17 gui files — mostly the call sites that exercise each functor-slot signature (validating the adapter API against real consumers) plus their files' other connects. Verified by the same checker + count parity; per-file complete. ~200 PMF sites across the rest of `src/gui` remain for WP4.3 (inventory via the tool's dry run).

**What the next session needs to know:**
- **WP3.2 (OAuth)** is untouched: `oauth1-login.cpp` still constructs `QOAuth1`; oauth2's QtNetworkAuth residue is exactly the 4 sites listed above. The RFC 5849 hand-roll + unit tests spec is in the plan.
- **WP3.3** picks up: the `redirected` tripwire, `RedirectPolicyAttribute` strip, and whatever the maintainer's first build log surfaces (`Qt::endl` in `site-add-cli-command.cpp` is one known Qt5.14-ism the qt4compat layer needs to cover if it doesn't already).
- `QT4_PREFIX` still absent here; conversion/verification ran against extracted 4.8.7 headers + moc only. No compile of lib/cli was attempted (per the 2026-08-12 maintainer re-scope, first build happens on their machines).

---

## 2026-08-12 — WP3.2: OAuth without QtNetworkAuth (RFC 5849 hand-roll + loopback callback server)

**Status:** done; Fable-reviewed in-session (the plan's `[Opus + Fable-review for OAuth1]` gate is discharged — review notes below). Statically complete against Qt 4.8.7 headers; signing core and callback server additionally **runtime-tested against real Qt 4.8.7 x86_64 libs** (see "verification"). Started in a prior session that died after writing the files but before any verification, commit, or notes; completed this session.

**New code (`src/lib/src/login/`):**
- `oauth1-signature.{h,cpp}` — all RFC 5849 primitives in one namespace: §3.6 percent-encoding, form-urlencoded parsing, RFC 2104 HMAC-SHA1 over `QCryptographicHash` (Qt4 has no `QMessageAuthenticationCode`), §3.4.1 base string (encode-then-sort normalization, URL query folded in), §3.4.2/§3.4.4 signatures, §3.5.1 `Authorization` header, nonce via the OpenSSL-backed `QRandomGenerator` shim.
- `oauth-callback-server.{h,cpp}` — minimal loopback `QTcpServer` HTTP handler replacing `QOAuthHttpServerReplyHandler`; parses the redirect's query string, answers with a "you may close this window" page, emits `callbackReceived(QVariantMap)`.
- `oauth1-login.{h,cpp}` — full three-legged RFC 5849 §2.1–2.3 flow over `NetworkManager` (temporary credentials → browser authorize → token exchange), replacing `QOAuth1`; `complementRequest` signs per-request. `qoauth1-setup.h` and `site-network-access-manager.{h,cpp}` deleted (QtNetworkAuth-era glue, no remaining references).
- `oauth2-login.cpp` — authorization-code flow re-implemented directly (authorize URL built by hand, code/token exchange through the same callback server); PKCE S256 via OpenSSL `EVP_Digest` (Qt4 `QCryptographicHash` stops at SHA-1). Windows custom-URL-protocol path dropped (Windows build gone since WP1.0). Client-credentials/password/refresh flows were already manual and are untouched.

**Verification (this session):**
- moc 4.8.7 accepts all three new/changed `Q_OBJECT` headers (yesterday's sweep predated these files — re-run, not reused). `connect-tool.py check`: 0 unresolved tree-wide, covering the new string-based connects.
- `g++ -fsyntax-only -std=c++14` against extracted Qt 4.8.7 headers + compat layer: all 4 implementation files and both test files, 0 errors.
- **RFC vectors run on real Qt 4.8.7:** built `oauth1-signature-test.cpp` + Catch2 (amalgamated) against the extracted `libQtCore.so.4.8.7` — 28/28 assertions pass at runtime, not just statically.
- **Twitter vector footnote:** Twitter's "creating a signature" doc prints `tnnArxj06cWHq44gCs1OSKk/jLY=` but that value corresponds to the doc's *original v1* URL (`/1/statuses/update.json`); the doc was later edited to `/1.1/` without recomputing (confirmed by computing both). The test asserts the correct value for the 1.1 base string it uses (`hCtSmYh+iHYCEqBWrE7C7hYmtUk=`), independently reproduced in Python (`hmac`/`hashlib` as oracle).
- **Callback server integration-tested on real Qt 4.8.7** (`src/e2e/qt4-spike/oauth-callback-server-test/`, committed): listen/port-collision, 404 for stray paths, percent- and plus-decoding, exactly-one emission, and response delivery when the handler tears the server down mid-signal.

**Bugs found & fixed during review (all in this session's commit):**
1. **Response-flush race (real, mutation-proven):** the login classes `deleteLater()` the server — and its `QTcpSocket` children — from inside `callbackReceived`. The socket's buffered HTTP response was destroyed with it: on real Qt 4.8.7 the browser gets connection-reset instead of the close-this-window page (login still completes; UX only). Fixed with `socket->flush()` before `disconnectFromHost()` in `writeResponse`. The committed integration test fails without the fix — verified by rebuilding with the `flush()` line stripped.
2. **OAuth1 dead-server lockout:** on `!isListening()` (port 58923 taken), `OAuth1Login::login()` bailed but kept the dead server object, so every later attempt failed instantly; OAuth2 already deleted+nulled. Made OAuth1 match.
3. **Qt4-isms in `oauth2-login.cpp`** (3 pre-existing, 2 from the dead session's new code): `QString::remove(QRegularExpression)` (no such Qt4 overload; compat `QRegularExpression` doesn't integrate with `QString` methods) → explicit trailing-`=` strip; `QStringList::join(' ')` ×2 (`QChar` overload is Qt 5.0) → `join(" ")`; `QDateTime::fromSecsSinceEpoch` (5.8) → `fromTime_t().toUTC()`; missing `#include <QJsonParseError>` (qjson4 forward-declares where Qt6 didn't).
4. **`src/tests/src/catch.h`:** `QUrl::toDisplayString()` (Qt 5.0) → `toString()` in the `StringMaker<QUrl>` — WP3.4 territory but one line and blocking the new tests' syntax check; landed here.

**Review notes (Fable, per the WP's stated focus — encoding/normalization corners):** §3.6 unreserved set is exact (`ALPHA/DIGIT/-._~`, uppercase hex, UTF-8 bytes); base string double-encodes correctly (encode-then-sort with encoded-value tie-breaker — the RFC 3.4.1.1 example with duplicate `a3` keys passes, errata-2550 corrected); default-port omission and case normalization per §3.4.1.2; signing key keeps the `&` for empty secrets (PLAINTEXT test covers); URL query folded into request parameters with `+`-as-space form-urlencoded semantics per §3.4.1.3.1; header form percent-encodes both key and value. `oauth_callback_confirmed` absence is logged, not fatal (pre-1.0a servers). The oauth2 "state deliberately not verified" behavior is inherited from upstream (some sites drop it) and now documented at the check site.

**What the next session needs to know:**
- WP3.3 is next. Known items list unchanged (`redirected` tripwire in `network-reply.cpp:138`, `RedirectPolicyAttribute` strip, `logger.h`'s `QMessageLogContext` — hit again during this WP's syntax checks and stubbed around, still unfixed). qjson4 include wiring was checked and is fine (top-level `include_directories` in `src/CMakeLists.txt:113` — don't re-diagnose).
- The extracted Qt 4.8.7 toolchain lives in earlier sessions' scratchpads under `/tmp/claude-1001/-home-sgr-barracuda-imgbrd-grabber/`: `a8339ef8-*/scratchpad/qt4root` (headers, moc, `libQtCore/libQtNetwork.so.4.8.7), `ceafe55a-*/scratchpad/qt4moc` (debs, re-extractable). `/tmp` survives reboots rarely — if gone, re-fetch the debs (`libqt4-dev`, `libqt4-dev-bin`, `libqtcore4`, `libqt4-network` from old-releases.ubuntu.com) per the WP0.1 notes.
- The `-fsyntax-only` harness (compat force-include + qt4root headers + qjson4 + stubs for known WP3.3 items) proved cheap and caught 5 real errors static moc/connect checks missed — worth running over each WP3.3 batch; flags are in this entry's session transcript and trivially reconstructable.
- A Catch2-native callback-server test was deliberately NOT added to `src/lib/tests` (fixed port 58923 → flaky under parallel CI); the e2e harness covers it. Revisit in WP3.4 only if the maintainer wants it in-suite.

## 2026-08-12 — WP3.3: residual compile sweep, lib + cli (212/212 TUs clean)

**Status:** done (commit `56c54f47`); statically complete per the maintainer's acceptance re-scope — every lib+cli TU (incl. cli tests and vendored analytics) passes `g++ -std=c++14 -fsyntax-only` against real Qt 4.8.7 headers with CMake-equivalent flags.

**Harness:** committed as `src/e2e/qt4-spike/syntax-sweep.sh` (sibling of `moc4-sweep.sh`). Qt 4.8.7 headers now live persistently at `~/barracuda/qt4root` (copied out of the doomed `/tmp` scratchpad). Parallelism is pinned to 2 — the 12-way variant OOM-killed its supervising session twice on this 1-core/1-GB box while the detached g++ jobs completed anyway. The script self-generates the two stub `.moc` files and a defaults-materialized `catch2/catch_user_config.hpp` (CMake normally `configure_file`s it).

**Starting point was 161/212** (51 failing TUs after WP3.1/3.2). Root causes and fixes, in descending frequency:
- `QStringList::join(char)` — no `QChar` overload before Qt 5.0; 11 sites → `join("…")`.
- Container brace-tables — `QMap` gets its `initializer_list` ctor in Qt 5.1. New `q4Map<K, V>({…})` builder in `qt4compat.h` (members can't be shimmed on); 15 tables converted mechanically (script kept the table bodies byte-identical), plus 2 in cli tests. `QSet` literal → `<<` idiom. Our own `QUrlQuery` shim gained a real init-list ctor instead (call site untouched).
- `QDateTime` secs-epoch family (5.8) → msec equivalents; `setOffsetFromUtc` → Qt4 `setUtcOffset` (same semantics).
- `QUrl::fileName` (5.2) → `urlFileName()` free function in `qt4compat.h`; `QUrl::query/setQuery` → `encodedQuery`-based rewrites.
- `QString::{remove,indexOf,contains}(QRegularExpression)` → `removeRegex`/`indexOfRegex`/`containsRegex` in `qregularexpression4.h`, joining WP3.2's `replaceRegex` convention.
- `QCryptographicHash::addData(QIODevice*)` (5.0) → 64 KiB read loops (2 sites); missing `<QCryptographicHash>`/`<QSslError>`/`<QDateTime>`/`<QStringList>` includes Qt6 pulled transitively.
- Metatypes: Qt4 auto-declares neither containers nor QObject pointers — `Q_DECLARE_METATYPE` for `QMap<QString, Token>` (via `TokenMap` typedef, token.h) and `ImageDownloader*` (image-downloader.h).
- Qt4 signals are protected: `emit other->signal()` (2 sites) → `QMetaObject::invokeMethod`; `QNetworkCookieJar::insertCookie/deleteCookie` (5.0) reimplemented on `PersistentCookieJar` with Qt5 semantics over the protected `allCookies`/`setAllCookies`.
- `QSet<QRegularExpression>` member behind a forward declaration (tag-filter-list.h) — Qt4's `QHash` needs the complete type at dtor instantiation → real include.
- qjson4 (vendor): added `QJsonValue::operator[]` (Qt 5.10), 3 monitor.cpp sites kept as-is.
- QJSValue shim: `call`/`callWithInstance` made const (Qt6 signature) by calling through an implicitly-shared copy; unblocks `const QJSValue` call sites.
- Vendored analytics (both `ganalytics.cpp` and `qt-google-analytics/`): PMF connect → macros, `UserAgentHeader` (5.15) → raw header, `QUrl::FullyEncoded` → compat `query()`, `QSysInfo::currentCpuArchitecture` (5.4) → compile-time arch, cross-object signal emit → `invokeMethod`.

**What the next session needs to know:**
- WP3.2's known-items list is discharged: the `redirected` tripwire, `RedirectPolicyAttribute`, and `QMessageLogContext` were all already fixed in the worktree this commit picked up; the sweep confirms them clean.
- `q4Map` deliberately needs explicit `<K, V>` args (braced initializers are a non-deduced context) — don't try to "simplify" that away.
- Runtime semantics NOT covered by a syntax sweep and worth eyeballing in WP3.4 test runs: `urlFileName` vs Qt5 `QUrl::fileName` on exotic paths, `PersistentCookieJar::insertCookie` normalization differences (Qt5 inserts verbatim; the cnam test path now normalizes via `setCookiesFromUrl`), and `q4Map` table ordering (identical: QMap sorts by key either way).
- Next: WP3.4 (cli test suite on real Qt4 libs) or WP4.x (gui) per the execution plan.
