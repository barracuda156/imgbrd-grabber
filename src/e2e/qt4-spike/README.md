# WP0.2 — QtScript spike

Standalone Qt4 QtScript harness, per `QT4_PORT_EXECUTION_PLAN.md`'s WP0.2. Not part of
the main CMake tree (that still targets Qt6) — build directly with Qt4's own qmake.

## Build

```
cd src/sites && npm install && npm run build   # produces helper.js + every Site/model.js
cd ../e2e/qt4-spike
$QT4_PREFIX/bin/qmake qt4-spike.pro && make
./qt4-spike-runner /path/to/imgbrd-grabber      # arg = repo root, defaults to cwd
```

No `moc` step is needed — the harness declares no `QObject`/`Q_OBJECT` types.

`fixtures/danbooru-posts.json` and `fixtures/e621-posts.json` are real API responses
(fetched 2026-08-11, `?limit=20`) committed so the harness doesn't depend on live
network access or the sites being reachable.

## What it checks

Items 1-7 from the WP0.2 checklist, against a bare `QScriptEngine`:

1. `JSON.parse`/`JSON.stringify` round-trip on the Danbooru fixture.
2. `Object.keys`, `Array.isArray`, `Object.defineProperty`, object-literal getters.
3. `Date.parse` on E621's `created_at` format (ISO 8601 with offset + milliseconds).
4. An uncaught, thrown exception's returned value exposes a usable `lineNumber`
   property (this is what `js-helpers.cpp` and `javascript-source-engine.cpp` read).
5. A `"use strict"` prologue is tolerated as a no-op.
6. The real compiled `helper.js` loads against a bare `Grabber = {}` + console stub.
7. Two JSON-only models (Danbooru, E621), end to end: the same
   `export var source = ` → `return ` wrap hack `javascript-source-engine.cpp:47`
   uses, then call `source.apis.json.search.parse(fixture)` and check the result.

`Grabber.regexMatches`-dependent sites are out of scope here (exercised after WP2.3).

## Result (2026-08-11, Qt 4.8.7, x86_64 Linux)

5 of 8 checks fail against the **current, unmodified** site sources — but the
failures aren't diffuse. They resolve to exactly three root causes, all "known
cheap fix" category (none of them indicate QtScript itself is broken):

- **Date.parse gap (item 3):** exactly what the WP flagged — old JSC's ISO parser
  returns `NaN` for `"2024-01-15T05:00:00.000-04:00"` (offset + milliseconds
  together). This is non-fatal at runtime (`Math.floor(NaN / 1000)` just yields a
  `NaN` field, doesn't throw) but needs the anticipated ISO `Date.parse` shim.

- **Reserved word as dot-accessed property (item 6, cascades to item 7):**
  `metas[key].default` in `helper.ts` (compiles straight through to
  `helper.js:263-264`). Qt4's QtScript engine doesn't allow ES3-reserved words as
  a `MemberExpression` property name via dot notation — ES5 relaxed this, this
  engine doesn't implement the relaxation. Because `helper.js` is evaluated as one
  script, this **one** occurrence throws a `SyntaxError` for the *entire file* —
  every `Grabber.*` helper becomes unavailable for every site, not just the
  function that contains it.

- **Reserved word as unquoted object-literal key (item 7, both sites):** the very
  common `tagFormat: { case: "lower" }` pattern. Same underlying restriction, the
  other syntactic position ES5 relaxed. Found in **23 occurrences across 19 site
  model files** (see `reserved-word-sweep.sh` output below) — `case:` (tag-name
  casing) and `default:` (assorted option defaults) are the two words that
  actually occur in this codebase.

Both are now fixed directly in `src/sites/helper.ts` and the 19 affected
`src/sites/*/model.ts` files (bracket notation / quoted keys — semantically
identical, safe under the current Qt6 build too, `npm test` and `tsc` both
still clean). **Items 6 and 7 pass cleanly** for both Danbooru and E621,
including a real end-to-end `parse()` call against the live-fetched fixtures.
Nothing else was found lurking behind these three. **Flagged for Fable review**
per `QT4_PORT_PROGRESS.md` — not because the fix is risky (it's a no-op under
any ES5+ engine), but because it's a source change made opportunistically
during an investigative WP rather than a purpose-built WP of its own.

Re-run the reserved-word census any time with:
```
./reserved-word-sweep.sh
```

## What's still open

- This was run on Linux x86_64 only. Nothing here is endianness-sensitive (pure
  JS-engine parse/JSON/Date semantics), so it should reproduce identically on
  your PPC/x86 Qt4 builds, but hasn't been confirmed there yet.
- The reserved-word fixes (#2 and #3) are committed on this branch; the
  Date.parse shim (#1) is not written yet (that belongs to WP2.4).
- **Fable-tier verdict is still open**, per the plan: QtScript vs. QuickJS
  fallback. My read: none of these three findings look structural (JSON isn't
  broken, enumeration order wasn't tested to be wrong, error objects work fine
  per item 4) — they're mechanical source-level fixes plus one well-understood
  shim, matching the "known cheap fixes" bucket the plan says does *not* trigger
  the fallback. That call is Fable's to make, not mine.
