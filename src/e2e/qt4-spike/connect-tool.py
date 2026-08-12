#!/usr/bin/env python3
"""Qt4 connect conversion + verification tool for the qt4-port branch (WP3.1/WP4.3).

Two modes:
  convert  - rewrite PMF-style connect()/disconnect()/QTimer::singleShot() calls
             to SIGNAL()/SLOT() macro form, using signal/slot signatures parsed
             from the project headers and (optionally) real Qt4 headers.
             Prints a report; sites it cannot resolve (lambdas, unknown members,
             members that are not declared as slots) are listed, never guessed.
  check    - sweep every SIGNAL(...)/SLOT(...) string in the given sources and
             verify a matching declaration exists (name + normalized signature,
             prefix-arity allowed for slot side of a connect pair). This is the
             static stand-in for the runtime QT_FATAL_WARNINGS protocol until
             maintainer builds exist.

Usage:
  connect-tool.py convert --qt4 /path/to/qt4/include SRC_DIR...  [--write]
  connect-tool.py check   --qt4 /path/to/qt4/include SRC_DIR...

Header parsing is deliberately regex-grade: it understands the section labels
(signals:, Q_SIGNALS:, public/protected/private slots:, Q_SLOTS:) and one
method declaration per ';', which matches both this codebase's and Qt4's
header style. It resolves inheritance through the parsed class graph.
"""

import os
import re
import sys

SECTION_RE = re.compile(
    r'^\s*(?:(public|protected|private)\s+)?(slots|Q_SLOTS|signals|Q_SIGNALS)\s*:'
)
ACCESS_RE = re.compile(r'^\s*(public|protected|private)\s*:')
CLASS_HEAD_RE = re.compile(
    r'\bclass\s+((?:[A-Z_][A-Z_0-9]*\s+)*)([A-Za-z_]\w*)\s*(?:final\s*)?((?::\s*[^{;]+?)?)\s*\{'
)
METHOD_RE = re.compile(r'(?:virtual\s+)?[\w:<>,\s&*]+?\b([A-Za-z_]\w*)\s*\(([^)]*)\)')


def normalize_type(t):
    """moc-style normalization of one parameter type."""
    t = t.strip()
    # drop default value
    t = t.split('=')[0].strip()
    # drop trailing parameter name (identifier not part of the type)
    m = re.match(r'^(.*?[\s&*>])([A-Za-z_]\w*)$', t)
    if m and m.group(2) not in ('int', 'bool', 'char', 'long', 'short', 'double', 'float', 'unsigned', 'qint64', 'quint64'):
        t = m.group(1).strip()
    # const T & -> T ; const T -> T
    t = re.sub(r'^const\s+', '', t)
    t = t.rstrip('&').strip()
    # collapse spaces around template/scope punctuation
    t = re.sub(r'\s+', ' ', t)
    t = t.replace(' <', '<').replace('< ', '<').replace(' >', '>').replace(' ,', ',').replace(', ', ',')
    t = t.replace(' *', '*').replace('* ', '*').replace(' :: ', '::')
    return t


def split_args(argstr):
    argstr = argstr.strip()
    if not argstr:
        return []
    args, depth, cur = [], 0, ''
    for c in argstr:
        if c == '<':
            depth += 1
        elif c == '>':
            depth -= 1
        if c == ',' and depth == 0:
            args.append(cur)
            cur = ''
        else:
            cur += c
    args.append(cur)
    return args


def normalize_args(argstr):
    return ','.join(normalize_type(a) for a in split_args(argstr))


def signature_variants(argstr):
    """All signatures moc registers for a declaration: the full one, plus one
    truncated clone per trailing defaulted parameter."""
    raw = split_args(argstr)
    variants = [','.join(normalize_type(a) for a in raw)]
    while raw and '=' in raw[-1]:
        raw = raw[:-1]
        variants.append(','.join(normalize_type(a) for a in raw))
    return variants


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    # mirror moc's view: content guarded by #if !defined(Q_MOC_RUN) is
    # invisible to moc (Qt uses this to make signals private to the compiler)
    text = re.sub(r'^\s*#\s*if[^\n]*!defined\(Q_MOC_RUN\)[^\n]*\n.*?^\s*#\s*endif[^\n]*', '',
                  text, flags=re.M | re.S)
    # drop remaining preprocessor lines so #if guards don't glue onto
    # declarations (worst case both #if/#else branches get recorded)
    text = re.sub(r'^\s*#[^\n]*(\\\n[^\n]*)*', '', text, flags=re.M)
    return text


class ClassInfo:
    def __init__(self, name):
        self.name = name
        self.bases = []
        self.signals = {}   # name -> [args, ...] (overloads)
        self.slots = {}


def class_body_extent(text, open_brace_end):
    """Given index just past a class's opening '{', return index of its '}'."""
    depth = 1
    i = open_brace_end
    n = len(text)
    while i < n and depth:
        c = text[i]
        if c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
        i += 1
    return i - 1


def collapse_braces(body):
    """Replace nested {...} blocks (inline bodies, enums, nested classes) with ';'."""
    prev = None
    while prev != body:
        prev = body
        body = re.sub(r'\{[^{}]*\}', ';', body)
    return body


def parse_header(path, classes):
    try:
        text = open(path, encoding='utf-8', errors='replace').read()
    except OSError:
        return
    text = strip_comments(text)
    for m in CLASS_HEAD_RE.finditer(text):
        name = m.group(2)
        cls = classes.setdefault(name, ClassInfo(name))
        base_clause = m.group(3).lstrip(':').strip()
        if base_clause:
            for b in base_clause.split(','):
                b = re.sub(r'^\s*(public|protected|private|virtual)\s+', '', b).strip()
                b = b.split('<')[0].strip()
                if b and b not in cls.bases:
                    cls.bases.append(b)
        body = text[m.end():class_body_extent(text, m.end())]
        body = collapse_braces(body)
        section = None
        pending = ''
        for line in body.split('\n'):
            sm = SECTION_RE.match(line)
            if sm:
                section = 'slots' if sm.group(2) in ('slots', 'Q_SLOTS') else 'signals'
                pending = ''
                continue
            if ACCESS_RE.match(line):
                section = None
                pending = ''
                continue
            if section is None:
                continue
            pending += ' ' + line.strip()
            if ';' not in pending:
                continue
            decls, pending = pending.rsplit(';', 1)
            for decl in decls.split(';'):
                decl = decl.strip()
                if not decl or decl.startswith('#') or '(' not in decl:
                    continue
                mm = METHOD_RE.search(decl)
                if not mm:
                    continue
                mname = mm.group(1)
                bucket = cls.signals if section == 'signals' else cls.slots
                bucket.setdefault(mname, [])
                for margs in signature_variants(mm.group(2)):
                    if margs not in bucket[mname]:
                        bucket[mname].append(margs)


def build_table(roots):
    classes = {}
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            for fn in filenames:
                # .cpp too: adapter QObject classes live in .cpp files
                # (functor-slot.cpp) precisely so only one target mocs them
                if fn.endswith('.h') or fn.endswith('.cpp'):
                    parse_header(os.path.join(dirpath, fn), classes)
    return classes


def lookup(classes, cname, member):
    """Return ('signal'|'slot', [args...]) for member on cname, walking bases."""
    seen = set()
    stack = [cname]
    while stack:
        c = stack.pop(0)
        if c in seen:
            continue
        seen.add(c)
        info = classes.get(c)
        if info is None:
            continue
        if member in info.signals:
            return 'signal', info.signals[member]
        if member in info.slots:
            return 'slot', info.slots[member]
        stack.extend(info.bases)
    return None, None


PMF_CONNECT_RE = re.compile(
    r'(?P<call>(?:QObject::)?(?P<kind>connect|disconnect))\s*\(\s*'
    r'(?P<sender>[^,;]+?)\s*,\s*&(?P<sclass>[A-Za-z_][\w:]*)::(?P<smember>\w+)\s*,\s*'
    r'(?P<recv>[^,;]+?)\s*,\s*&(?P<rclass>[A-Za-z_][\w:]*)::(?P<rmember>\w+)\s*'
    r'(?P<extra>,\s*Qt::\w+(?:\s*\|\s*Qt::\w+)*\s*)?\)'
)
PMF_SINGLESHOT_RE = re.compile(
    r'QTimer::singleShot\s*\(\s*(?P<msec>[^,;]+?)\s*,\s*(?P<recv>[^,;]+?)\s*,\s*'
    r'&(?P<rclass>[A-Za-z_][\w:]*)::(?P<rmember>\w+)\s*\)'
)


def convert_file(path, classes, write):
    src = open(path, encoding='utf-8').read()
    out = src
    report = []

    def sub_connect(m):
        sclass, smember = m.group('sclass'), m.group('smember')
        rclass, rmember = m.group('rclass'), m.group('rmember')
        skind, ssigs = lookup(classes, sclass.split('::')[0], smember)
        rkind, rsigs = lookup(classes, rclass.split('::')[0], rmember)
        if skind != 'signal':
            report.append(f'UNRESOLVED signal {sclass}::{smember} — left as-is')
            return m.group(0)
        if rkind is None:
            report.append(f'NOT-A-SLOT {rclass}::{rmember} — declare it as a slot, left as-is')
            return m.group(0)
        ssig = ssigs[0]
        # pick the receiver overload that is a prefix of the signal args
        rsig = None
        for cand in rsigs:
            if ssig == cand or ssig.startswith(cand + ',') or cand == '':
                rsig = cand
                break
        if rsig is None:
            report.append(f'ARG-MISMATCH {sclass}::{smember}({ssig}) -> {rclass}::{rmember}{rsigs} — left as-is')
            return m.group(0)
        rmacro = 'SIGNAL' if rkind == 'signal' else 'SLOT'
        extra = m.group('extra') or ''
        text = (f"{m.group('call')}({m.group('sender')}, SIGNAL({smember}({ssig})), "
                f"{m.group('recv')}, {rmacro}({rmember}({rsig})){extra})")
        report.append(f'OK {smember}({ssig}) -> {rmacro} {rmember}({rsig})')
        return text

    def sub_singleshot(m):
        rclass, rmember = m.group('rclass'), m.group('rmember')
        rkind, rsigs = lookup(classes, rclass.split('::')[0], rmember)
        if rkind is None:
            report.append(f'NOT-A-SLOT (singleShot) {rclass}::{rmember} — left as-is')
            return m.group(0)
        rmacro = 'SIGNAL' if rkind == 'signal' else 'SLOT'
        if '' not in rsigs:
            report.append(f'ARG-MISMATCH (singleShot) {rclass}::{rmember}{rsigs} — left as-is')
            return m.group(0)
        report.append(f'OK singleShot -> {rmacro} {rmember}()')
        return f"QTimer::singleShot({m.group('msec')}, {m.group('recv')}, {rmacro}({rmember}()))"

    out = PMF_CONNECT_RE.sub(sub_connect, out)
    out = PMF_SINGLESHOT_RE.sub(sub_singleshot, out)
    if report:
        print(f'--- {path}')
        for r in report:
            print('   ', r)
    if write and out != src:
        open(path, 'w', encoding='utf-8').write(out)
    return out != src


MACRO_USE_RE = re.compile(r'\b(SIGNAL|SLOT)\s*\(\s*(\w+)\s*\(([^)]*)\)\s*\)')


def check_file(path, classes, declared):
    src = strip_comments(open(path, encoding='utf-8').read())
    bad = []
    for m in MACRO_USE_RE.finditer(src):
        macro, name, args = m.group(1), m.group(2), normalize_args(m.group(3))
        want = 'signal' if macro == 'SIGNAL' else 'slot'
        if (want, name, args) not in declared:
            bad.append(f'{macro}({name}({args})) — no matching {want} declaration found anywhere')
    if bad:
        print(f'--- {path}')
        for b in bad:
            print('   ', b)
    return len(bad)


def main():
    args = sys.argv[1:]
    if not args or args[0] not in ('convert', 'check'):
        print(__doc__)
        return 2
    mode = args.pop(0)
    write = '--write' in args
    args = [a for a in args if a != '--write']
    qt4 = None
    if '--qt4' in args:
        i = args.index('--qt4')
        qt4 = args[i + 1]
        del args[i:i + 2]
    roots = args
    table_roots = list(roots)
    # always include the whole src tree for declarations (senders/receivers
    # may be declared outside the converted dirs)
    table_roots.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
    if qt4:
        table_roots.append(qt4)
    classes = build_table(table_roots)
    print(f'[table] {len(classes)} classes parsed')

    cpps = []
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            if 'vendor' + os.sep + 'lexbor' in dirpath or os.sep + 'tests' in dirpath:
                continue
            for fn in filenames:
                if fn.endswith('.cpp') and '.tmp.' not in fn:
                    cpps.append(os.path.join(dirpath, fn))

    if mode == 'convert':
        changed = 0
        for f in sorted(cpps):
            changed += convert_file(f, classes, write)
        print(f'[convert] {changed} files {"changed" if write else "would change (dry run; use --write)"}')
    else:
        declared = set()
        for info in classes.values():
            for n, sigs in info.signals.items():
                for s in sigs:
                    declared.add(('signal', n, s))
            for n, sigs in info.slots.items():
                for s in sigs:
                    declared.add(('slot', n, s))
        total = 0
        for f in sorted(cpps):
            total += check_file(f, classes, declared)
        print(f'[check] {total} unresolved macro uses')
        return 1 if total else 0
    return 0


if __name__ == '__main__':
    sys.exit(main())
