#!/usr/bin/env python3
#
# Builds the online fixture library's index: fixture-index.json, the file
# the app's "Search online" (Add Fixture) reads. Sources, in order:
#
#   qlcplus  QLC+'s own fixture library (resources/fixtures of a QLC+
#            checkout at a known commit). Files are served from
#            raw.githubusercontent.com at that commit, so they aren't copied.
#   ofl      the Open Fixture Library's QLC+ export (a folder of .qxf made by
#            OFL's `cli/export-fixture.js -p qlcplus_4.12.2 -a`). Copied
#            under <out>/ofl/ and served beside the index.
#
# Every file passes the index gate before it is listed (docs/features/
# fixture-library.md, "How fixtures are checked"):
#
#   size      at most 1 MB
#   xml       parses; root is a FixtureDefinition
#   schema    resources/schemas/fixture.xsd
#   shape     Manufacturer, Model and Type set; at least one Mode; every
#             mode channel names a channel the file defines; at most 512
#             channels a mode
#   tool      QLC+'s resources/fixtures/scripts/fixtures-tool.py --validate
#   dupe      one manufacturer + model a source; an OFL fixture that QLC+
#             already has (same names, case and punctuation aside) is left
#             to QLC+'s copy
#
# A file that fails is left out and listed in the report with its reasons;
# the index is still written. Our engine loads each file on the person's
# computer before it is used (FixtureIndex::check); to run that over a whole
# built index by hand, FixtureIndex_Test::everyIndexedDefinitionLoads with
# QLC_FIXTURE_INDEX_DIR=<out> (and QLC_FIXTURE_INDEX_QLCPLUS=<qlcplus dir>).
#
#   tools/fixture-index.py build --qlcplus DIR --qlcplus-commit SHA
#                                [--ofl DIR --ofl-commit SHA]
#                                --out DIR [--report FILE]
#   tools/fixture-index.py self-test
#
# The app trusts the index the way the updater trusts a release: HTTPS from
# GitHub, and each file's SHA-256 in the index is checked before it is used.

import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

try:
    from lxml import etree
except ImportError:  # pragma: no cover
    sys.exit('fixture-index.py needs python lxml (pip install lxml)')

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
FIXTURES = os.path.join(REPO, 'resources', 'fixtures')
SCHEMA = os.path.join(REPO, 'resources', 'schemas', 'fixture.xsd')
TOOL = os.path.join(FIXTURES, 'scripts', 'fixtures-tool.py')
NS = '{http://www.qlcplus.org/FixtureDefinition}'
INDEX_FORMAT = 1
MAX_BYTES = 1024 * 1024
MAX_MODE_CHANNELS = 512

QLCPLUS_RAW = 'https://raw.githubusercontent.com/mcallegari/qlcplus/%s/resources/fixtures/%s'
SOURCES = {
    'qlcplus': {
        'name': 'QLC+ fixture library',
        'license': 'Apache-2.0',
        'home': 'https://github.com/mcallegari/qlcplus/tree/master/resources/fixtures',
    },
    'ofl': {
        'name': 'Open Fixture Library',
        'license': 'MIT',
        'home': 'https://open-fixture-library.org/',
    },
}


def norm(text):
    """Manufacturer/model key: case, spaces and punctuation aside."""
    return re.sub(r'[^a-z0-9]', '', (text or '').lower())


def qxf_files(folder):
    out = []
    for root, dirs, names in os.walk(folder):
        dirs[:] = sorted(d for d in dirs if d != 'scripts')
        for n in sorted(names):
            if n.endswith('.qxf'):
                out.append(os.path.relpath(os.path.join(root, n), folder).replace(os.sep, '/'))
    return out


_schema = None


def schema():
    global _schema
    if _schema is None:
        _schema = etree.XMLSchema(etree.parse(SCHEMA))
    return _schema


def text(root, tag):
    node = root.find(NS + tag)
    return (node.text or '').strip() if node is not None else ''


def check_file(path):
    """(entry fields, [reasons]) for one .qxf; entry is None when it failed."""
    reasons = []
    size = os.path.getsize(path)
    if size > MAX_BYTES:
        return None, ['size: %d bytes, over %d' % (size, MAX_BYTES)]
    with open(path, 'rb') as f:
        data = f.read()
    try:
        doc = etree.fromstring(data, etree.XMLParser(resolve_entities=False, no_network=True))
    except etree.XMLSyntaxError as e:
        return None, ['xml: %s' % e]
    if doc.tag != NS + 'FixtureDefinition':
        return None, ['xml: root is %s, not FixtureDefinition' % doc.tag]

    sch = schema()
    if not sch.validate(etree.ElementTree(doc)):
        err = sch.error_log.last_error
        reasons.append('schema: line %s: %s' % (err.line, err.message) if err else 'schema: invalid')

    manufacturer, model, ftype = text(doc, 'Manufacturer'), text(doc, 'Model'), text(doc, 'Type')
    for name, value in (('Manufacturer', manufacturer), ('Model', model), ('Type', ftype)):
        if not value:
            reasons.append('shape: no %s' % name)
    channels = {c.get('Name') for c in doc.findall(NS + 'Channel')}
    modes = []
    for mode in doc.findall(NS + 'Mode'):
        used = mode.findall(NS + 'Channel')
        if len(used) > MAX_MODE_CHANNELS:
            reasons.append('shape: mode "%s" has %d channels' % (mode.get('Name'), len(used)))
        for ch in used:
            if (ch.text or '') not in channels:
                reasons.append('shape: mode "%s" uses undefined channel "%s"'
                               % (mode.get('Name'), ch.text or ''))
        modes.append({'name': mode.get('Name') or '', 'channels': len(used)})
    if not modes:
        reasons.append('shape: no Mode')

    creator = doc.find(NS + 'Creator')
    entry = {
        'manufacturer': manufacturer,
        'model': model,
        'type': ftype,
        'modes': modes,
        'creator': text(creator, 'Name') if creator is not None else '',
        'version': text(creator, 'Version') if creator is not None else '',
        'author': text(creator, 'Author') if creator is not None else '',
        'sha256': hashlib.sha256(data).hexdigest(),
        'size': size,
    }
    return (None if reasons else entry), reasons


def run_fixtures_tool(paths):
    """{path: [reasons]} from QLC+'s fixtures-tool.py --validate.

    The tool reads ../colorfilters from its working directory and stops on a
    space in a file name, so it runs in resources/fixtures on copies with
    safe names."""
    found = {}
    if not paths:
        return found
    with tempfile.TemporaryDirectory() as tmp:
        names = {}
        for i, p in enumerate(paths):
            copy = os.path.join(tmp, 'f%05d.qxf' % i)
            shutil.copyfile(p, copy)
            names[copy] = p
        r = subprocess.run([sys.executable, TOOL, '--validate', tmp], cwd=FIXTURES,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        for line in r.stdout.decode('utf-8', 'replace').splitlines():
            for copy, orig in names.items():
                if line.startswith(copy):
                    msg = line[len(copy):].lstrip(': ').strip()
                    found.setdefault(orig, []).append('tool: ' + msg)
                    break
    return found


def gate_source(folder):
    """[(relative path, entry or None, reasons)] for every .qxf in folder."""
    rels = qxf_files(folder)
    results = [(rel,) + check_file(os.path.join(folder, rel)) for rel in rels]
    tool = run_fixtures_tool([os.path.join(folder, rel) for rel, entry, _r in results if entry])
    out, seen = [], set()
    for rel, entry, reasons in results:
        reasons = list(reasons) + tool.get(os.path.join(folder, rel), [])
        if not reasons:
            key = (norm(entry['manufacturer']), norm(entry['model']))
            if key in seen:
                reasons.append('dupe: %s %s is listed twice' % (entry['manufacturer'], entry['model']))
            seen.add(key)
        out.append((rel, None if reasons else entry, reasons))
    return out


def build(args):
    fixtures, rejected = [], []
    sources = {}
    qlc_keys = set()

    if args.qlcplus:
        sources['qlcplus'] = dict(SOURCES['qlcplus'], commit=args.qlcplus_commit)
        for rel, entry, reasons in gate_source(args.qlcplus):
            if entry is None:
                rejected.append({'source': 'qlcplus', 'file': rel, 'reasons': reasons})
                continue
            qlc_keys.add((norm(entry['manufacturer']), norm(entry['model'])))
            entry.update(source='qlcplus', file=rel,
                         url=QLCPLUS_RAW % (args.qlcplus_commit, rel))
            fixtures.append(entry)

    if args.ofl:
        sources['ofl'] = dict(SOURCES['ofl'], commit=args.ofl_commit)
        dest = os.path.join(args.out, 'ofl')
        if os.path.isdir(dest):
            shutil.rmtree(dest)
        for rel, entry, reasons in gate_source(args.ofl):
            if entry is not None and (norm(entry['manufacturer']), norm(entry['model'])) in qlc_keys:
                continue    # QLC+'s own copy is listed; not a failure
            if entry is None:
                rejected.append({'source': 'ofl', 'file': rel, 'reasons': reasons})
                continue
            target = os.path.join(dest, rel)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            shutil.copyfile(os.path.join(args.ofl, rel), target)
            entry.update(source='ofl', file=rel, url='ofl/' + rel)
            fixtures.append(entry)

    fixtures.sort(key=lambda e: (e['manufacturer'].lower(), e['model'].lower(), e['source']))
    index = {
        'format': INDEX_FORMAT,
        'generated': datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ'),
        'sources': sources,
        'fixtures': fixtures,
    }
    os.makedirs(args.out, exist_ok=True)
    with open(os.path.join(args.out, 'fixture-index.json'), 'w', encoding='utf-8') as f:
        json.dump(index, f, ensure_ascii=False, indent=0, sort_keys=True)
        f.write('\n')

    report = ['# Fixture index', '',
              '%d fixtures listed, %d left out.' % (len(fixtures), len(rejected)), '']
    for src in sources:
        n = sum(1 for e in fixtures if e['source'] == src)
        report.append('- %s (%s): %d listed' % (sources[src]['name'], sources[src]['commit'], n))
    if rejected:
        report += ['', '## Left out', '']
        for r in rejected:
            report.append('- %s `%s`: %s' % (r['source'], r['file'], '; '.join(r['reasons'])))
    report_text = '\n'.join(report) + '\n'
    if args.report:
        with open(args.report, 'w', encoding='utf-8') as f:
            f.write(report_text)
    print(report[2])
    return index, rejected


# --- self-test -------------------------------------------------------------

GOOD = '''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE FixtureDefinition>
<FixtureDefinition xmlns="http://www.qlcplus.org/FixtureDefinition">
 <Creator><Name>Q Light Controller Plus</Name><Version>4.14.4</Version><Author>Test</Author></Creator>
 <Manufacturer>%(man)s</Manufacturer>
 <Model>%(model)s</Model>
 <Type>Dimmer</Type>
 <Channel Name="Intensity" Preset="IntensityDimmer"/>
 <Mode Name="1 Channel">
  <Channel Number="0">%(chan)s</Channel>
 </Mode>
 <Physical>
  <Bulb Type="LED" Lumens="0" ColourTemperature="0"/>
  <Dimensions Weight="1" Width="100" Height="100" Depth="100"/>
  <Lens Name="Other" DegreesMin="0" DegreesMax="0"/>
  <Focus Type="Fixed" PanMax="0" TiltMax="0"/>
  <Technical PowerConsumption="10" DmxConnector="3-pin"/>
 </Physical>
</FixtureDefinition>
'''


def self_test():
    ok = True

    def expect(cond, what):
        nonlocal ok
        print(('ok    ' if cond else 'FAIL  ') + what)
        ok = ok and cond

    with tempfile.TemporaryDirectory() as tmp:
        qlc, ofl, out = (os.path.join(tmp, d) for d in ('qlc', 'ofl', 'out'))

        def put(folder, rel, body):
            p = os.path.join(folder, rel)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, 'w', encoding='utf-8') as f:
                f.write(body)

        put(qlc, 'Acme/Acme-Dim.qxf', GOOD % dict(man='Acme', model='Dim', chan='Intensity'))
        put(qlc, 'Acme/Acme-Broken.qxf', '<FixtureDefinition')
        put(qlc, 'Acme/Acme-Ghost.qxf', GOOD % dict(man='Acme', model='Ghost', chan='Nope'))
        put(qlc, 'Acme/Acme-Zz-Dim.qxf', GOOD % dict(man='ACME', model='dim', chan='Intensity'))
        put(ofl, 'acme/Acme-Dim.qxf', GOOD % dict(man='Acme', model='DIM', chan='Intensity'))
        put(ofl, 'beta/Beta-Par.qxf', GOOD % dict(man='Beta', model='Par', chan='Intensity'))
        put(ofl, 'beta/Beta-Huge.qxf', GOOD % dict(man='Beta', model='Huge', chan='Intensity')
            + '<!--' + 'x' * MAX_BYTES + '-->')

        ns = argparse.Namespace(qlcplus=qlc, qlcplus_commit='abc123', ofl=ofl,
                                ofl_commit='def456', out=out, report=os.path.join(tmp, 'r.md'))
        index, rejected = build(ns)
        names = sorted((e['source'], e['manufacturer'], e['model']) for e in index['fixtures'])
        expect(names == [('ofl', 'Beta', 'Par'), ('qlcplus', 'Acme', 'Dim')],
               'listed: one QLC+ dimmer and the OFL par (got %s)' % names)
        why = {r['file']: ' '.join(r['reasons']) for r in rejected}
        expect('xml:' in why.get('Acme/Acme-Broken.qxf', ''), 'a broken file is left out (xml)')
        expect('undefined channel' in why.get('Acme/Acme-Ghost.qxf', ''),
               'a mode naming a missing channel is left out (shape)')
        expect('dupe:' in why.get('Acme/Acme-Zz-Dim.qxf', ''), 'a second Acme Dim is left out (dupe)')
        expect('size:' in why.get('beta/Beta-Huge.qxf', ''), 'a file over 1 MB is left out (size)')
        expect('acme/Acme-Dim.qxf' not in why, "OFL's copy of a QLC+ fixture is skipped, not failed")
        qd = next(e for e in index['fixtures'] if e['source'] == 'qlcplus')
        expect(qd['url'] == QLCPLUS_RAW % ('abc123', 'Acme/Acme-Dim.qxf'), 'QLC+ files link the pinned commit')
        with open(os.path.join(qlc, 'Acme/Acme-Dim.qxf'), 'rb') as f:
            expect(qd['sha256'] == hashlib.sha256(f.read()).hexdigest(), 'sha256 is of the file bytes')
        od = next(e for e in index['fixtures'] if e['source'] == 'ofl')
        expect(od['url'] == 'ofl/beta/Beta-Par.qxf'
               and os.path.isfile(os.path.join(out, 'ofl', 'beta', 'Beta-Par.qxf')),
               'OFL files are copied beside the index, linked relatively')
        expect(od['modes'] == [{'name': '1 Channel', 'channels': 1}], 'modes and channel counts listed')
        expect(set(index['sources']) == {'qlcplus', 'ofl'}
               and index['sources']['ofl']['license'] == 'MIT', 'sources carry commit and license')

        # QLC+'s own tool catches what the schema doesn't (here: a bad power value).
        bad = GOOD.replace('PowerConsumption="10"', 'PowerConsumption="0"')
        put(qlc, 'Acme/Acme-Zero.qxf', bad % dict(man='Acme', model='Zero', chan='Intensity'))
        res = {rel: reasons for rel, _e, reasons in gate_source(qlc)}
        expect(any(r.startswith('tool:') for r in res['Acme/Acme-Zero.qxf']),
               "fixtures-tool's findings leave a file out (got %s)" % res['Acme/Acme-Zero.qxf'])

    # Every definition we ship passes the gate (keeps the gate honest).
    shipped = gate_source(FIXTURES)
    failed = [(rel, r) for rel, e, r in shipped if e is None and not r[0].startswith('dupe:')]
    expect(not failed, 'all %d shipped definitions pass (failed: %s)' % (len(shipped), failed[:3]))
    print('self-test %s' % ('passed' if ok else 'FAILED'))
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description='Build the online fixture library index.')
    sub = ap.add_subparsers(dest='cmd', required=True)
    b = sub.add_parser('build')
    b.add_argument('--qlcplus', help="QLC+'s resources/fixtures folder")
    b.add_argument('--qlcplus-commit', default='master')
    b.add_argument('--ofl', help="folder of OFL's QLC+ export")
    b.add_argument('--ofl-commit', default='master')
    b.add_argument('--out', required=True)
    b.add_argument('--report')
    sub.add_parser('self-test')
    args = ap.parse_args()
    if args.cmd == 'self-test':
        return self_test()
    build(args)
    return 0


if __name__ == '__main__':
    sys.exit(main())
