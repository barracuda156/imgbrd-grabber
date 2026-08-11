#!/usr/bin/env bash
# Companion to the WP0.2 QtScript spike. Qt4's QtScript engine (old JSC-derived)
# rejects ES3-reserved words used as unquoted object-literal keys ({ case: "x" })
# or dot-accessed member names (obj.default) -- ES5 relaxed both, this engine
# doesn't honor the relaxation. A single instance anywhere in helper.js is fatal:
# it's evaluated as one script, so one bad token blocks Grabber.* for every site.
#
# This greps the *compiled* output (run `cd src/sites && npm run build` first)
# for both patterns so the list can be re-checked as the site catalog grows.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
SITES="$ROOT/src/sites"
RESERVED='default|class|new|delete|export|import|function|var|in|instanceof|typeof|public|private|protected|static|interface|package|implements|enum|extends|super|case|catch|do|else|finally|for|if|return|switch|throw|try|void|while|with|break|continue|const|let|null|true|false|debugger|yield'

echo "== unquoted reserved-word object-literal keys =="
grep -rnE "^\s*(${RESERVED}):\s" --include="*.js" "$SITES" | grep -v node_modules | sort || true

echo
echo "== reserved-word dot-access (member expressions) =="
grep -rnE "\.(${RESERVED})\b" --include="*.js" "$SITES" | grep -v node_modules \
  | grep -vE '\.default\(|\.in\(|\.new\(|\.case\(' | sort || true
