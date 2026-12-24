"""Freeze, acquire and verify T31 prospective neutral veto decisions."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import digest, read
from t22_replay import receipts
from t25_replay import donor
from t25_response_acquire import checkpins
from t28_live_open import BINARY, TOOL
from t28_founders import manifest, seal
from t31_forecast import LANES, REPLICATES
from t31_forecast_small import tiny
from t31_live_open import GROUPS, HERE, TABLES, FILES, TIMES, founders, freeze
import t31_live_measure as measure

POLICIES = ('t31_live_open.py t31_live_run.py t31_live_measure.py t31_founders.py '
            't30_live_measure.py t30_live_run.py t30_live_open.py t30_founders.py t29_founders.py t29_live_open.py t29_live_measure.py t28_live_labels.py '
            't28_live_run.py t28_founders.py t26_live.py t22_audit.py t21_live.py t21_acquire.py '
            't20_live.py t20_menu.py t19_native.py t18_policy.py').split()
PINS = ['protocol.sha256', 'sources.sha256', 'prospective.sha256', 'continuation.sha256',
        'raw.sha256', 'release.sha256', '../exchange/tables.sha256']
ARCHIVE = 't31-live-archive.sha256'
PROBES = 't31-founder-probes.sha256'


def inputs(root, live):
    folder = live.parent / 'temporal'
    check((folder / PROBES).read_text() == founders.probe_lock(folder), 'changed trigger')
    check((folder / 't31-founder-draws.sha256').read_text() == founders.draws_lock(folder),
          'changed independent probes')
    check((folder / 't31-founder-decisions.sha256').read_text() == founders.price_lock(folder),
          'changed founder pledge')
    check((folder / 't31-founder-policy.sha256').read_text() == founders.policy(folder) ==
          (live / 'protocol.sha256').read_text(), 'changed policy')
    check(digest(root / BINARY) == TOOL, 'wrong TBR tool')
    return manifest(HERE, POLICIES)


def prospective(live):
    return manifest(live, [*FILES, 'protocol.sha256', 'sources.sha256', '../temporal/'+PROBES])


def verify(root, live):
    check(inputs(root, live) == (live / 'sources.sha256').read_text(), 'source drift')
    check(prospective(live) == (live / 'prospective.sha256').read_text(), 'forecast drift')
    checkpins(live, live / 'observations.sha256')
    times = read(live / TIMES)
    check(len(times) == GROUPS*LANES*REPLICATES and all(
        int(r['wall_ns']) > 0 and int(r['cpu_ns']) > 0 for r in times), 'incomplete measurements')


def prepare(root, live):
    from t31_live_report import key, validate
    live.mkdir(parents=True, exist_ok=True)
    check(all(p.name == 'protocol.sha256' for p in live.iterdir()), 'expected just the policy')
    seal(live / 'protocol.sha256', founders.policy(live.parent / 'temporal'))
    seal(live / 'sources.sha256', inputs(root, live))
    freeze(root, live, live)
    offers = defaultdict(list)
    for r in read(live / FILES[1]):
        offers[key(r)].append(r)
    signatures = {key(r): r for r in read(live / FILES[3])}
    for c in read(live / FILES[2]):
        validate(c, offers, signatures)
    check(not any(live.glob('donors-*')), 'premature continuation')
    seal(live / 'observations.sha256', manifest(live, [TIMES]))
    seal(live / 'prospective.sha256', prospective(live))
    verify(root, live)
    print('T31 prospective lock', digest(live / 'prospective.sha256'), flush=True)


def acquire(root, live):
    verify(root, live)
    check(not any(live.glob('donors-*')) and not (live / 'continuation.sha256').exists(),
          'already sampled')
    seal(live / 'continuation.sha256', manifest(live, ['prospective.sha256']))
    measure.collect(root, live, live)
    verify(root, live)
    records = list(measure.RAW)
    for folder in live.glob('donors-*'):
        for pattern in ('*.tsv', 'native/*', 'donor/*/start.pb', 'donor/*/offer/witness.pb'):
            records.extend(p.relative_to(live) for p in folder.glob(pattern))
    seal(live / 'raw.sha256', manifest(live, records))


def native(root, live):
    tool = root / BINARY
    batches = jobs = calls = 0
    for g in range(GROUPS):
        for lane in range(LANES):
            folder = live / f'donors-{g}-{lane}'
            with TemporaryDirectory() as name:
                a, b = receipts(tool, folder, Path(name))
                batches += a
                jobs += b
            for r in read(folder / 'donors.tsv'):
                with TemporaryDirectory() as name:
                    donor(tool, folder / 'donor' / r['source'] / 'start.pb', Path(name)/'replay', r)
                    calls += 1
    print('T31 native batches, charts and donations', batches, jobs, calls, flush=True)


def replay(root, live, audit):
    from t31_live_report import summarize
    from t31_exchange import build
    with TemporaryDirectory() as name:
        dest = Path(name)
        if audit:
            freeze(root, live, dest)
            measure.collect(root, live, dest, True)
        summarize(live, dest)
        for p in dest.iterdir():
            check(digest(p) == digest(live / p.name), 'numerical replay '+p.name)
    with TemporaryDirectory() as name:
        dest = Path(name)
        build(live, root, dest)
        checkpins(dest, live.parent / 'exchange/tables.sha256')
    tiny()
    if audit:
        native(root, live)


def finish(root, live, mode):
    verify(root, live)
    for pin in ('continuation.sha256', 'raw.sha256'):
        checkpins(live, live / pin)
    if mode == 'native':
        native(root, live)
        return
    from t31_live_report import summarize, PUBLISH
    import t31_exchange as exchange
    folder = live.parent / 'exchange'
    if mode in ('run', 'continue', 'report'):
        summarize(live, live)
        folder.mkdir(exist_ok=True)
        exchange.build(live, root, folder)
        seal(folder / 'tables.sha256', manifest(folder, exchange.FILES))
        seal(live / 'release.sha256', manifest(live, PUBLISH))
    checkpins(live, live / 'release.sha256')
    checkpins(folder, folder / 'tables.sha256')
    if mode == 'publish':
        TABLES.mkdir(parents=True, exist_ok=True)
        for f in [*PUBLISH, TIMES]:
            copyfile(live / f, TABLES / f)
        for f in exchange.FILES:
            if f.startswith('t31-'):
                copyfile(folder / f, TABLES / f)
        (TABLES / ARCHIVE).write_text(manifest(live, PINS))
    if mode in ('check', 'publish', 'audit'):
        checkpins(TABLES, live / 'release.sha256')
        check(manifest(live, PINS) == (TABLES / ARCHIVE).read_text(), 'archive drift')
        for f in exchange.FILES:
            if f.startswith('t31-'):
                check(digest(folder / f) == digest(TABLES / f), 'exchange drift')
        replay(root, live, mode == 'audit')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('run', 'freeze', 'continue', 'report', 'check',
                                         'publish', 'audit', 'native'))
    parser.add_argument('live', type=Path)
    parser.add_argument('root', type=Path)
    a = parser.parse_args()
    root, live = a.root.resolve(), a.live.resolve()
    check(live.name == 'live', 'expected archive ending /live')
    if a.mode in ('run', 'freeze'):
        prepare(root, live)
    if a.mode in ('run', 'continue'):
        acquire(root, live)
    if a.mode != 'freeze':
        finish(root, live, a.mode)


if __name__ == '__main__':
    main()
