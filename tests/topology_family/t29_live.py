"""Lock, acquire and verify all forecast, native trajectory and exchange records for T29."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import digest, read
from t22_replay import receipts
from t25_replay import donor
from t25_response_acquire import checkpins
from t28_live_open import BINARY, TOOL
from t29_live_open import GROUPS, HERE, TABLES, founders
from t29_forecast_small import tiny
import t29_forecast as forecast
import t29_live_measure as measure
import t29_exchange as exchange

POLICIES = ('t29_live_protocol.txt t29_forecast.py t29_live_open.py t29_live_run.py t29_founders.py '
            't28_live_open.py t28_live_run.py t28_founders.py t26_live.py t24_predict.py '
            't22_audit.py t21_live.py t21_acquire.py t20_live.py t20_menu.py t19_replan.py '
            't19_native.py t18_policy.py a15_founder.py').split()
PINS = ['policies.sha256', 'prospective.sha256', 'continuation.sha256', 'raw.sha256',
        'release.sha256', '../exchange/tables.sha256']
ARCHIVE = 't29-live-archive.sha256'
PROBES = 't29-founder-probes.sha256'
manifest = founders.manifest


def seal(path, content):
    with path.open('x') as out:
        out.write(content)


def inputs(root, live):
    folder = live.parent / 'temporal'
    check((folder / PROBES).read_text() == founders.probe_lock(folder), 'changed trigger')
    check((folder / 't29-founder-decisions.sha256').read_text() == founders.price_lock(folder),
          'changed founder pledge')
    check(digest(root / BINARY) == TOOL, 'wrong TBR tool')
    return manifest(HERE, POLICIES)


def prospective(live):
    names = [*forecast.FILES, 'policies.sha256', '../temporal/'+PROBES]
    names.extend(p.relative_to(live) for p in live.glob('screen-*/native/*'))
    return manifest(live, names)


def verify(root, live):
    check(inputs(root, live) == (live / 'policies.sha256').read_text(), 'policy drift')
    check(prospective(live) == (live / 'prospective.sha256').read_text(), 'forecast drift')


def freeze(root, live):
    check(not live.exists() or not any(live.iterdir()), 'expected empty live output')
    live.mkdir(parents=True, exist_ok=True)
    seal(live / 'policies.sha256', inputs(root, live))
    forecast.freeze(root, live, live)
    check(not any(live.glob('donors-*')), 'premature continuation')
    seal(live / 'prospective.sha256', prospective(live))
    verify(root, live)
    print('T29 prospective lock', digest(live / 'prospective.sha256'), flush=True)


def acquire(root, live):
    verify(root, live)
    check(not any(live.glob('donors-*')), 'already sampled')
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
        for stem in ('screen', 'donors'):
            with TemporaryDirectory() as name:
                a, b = receipts(tool, live / f'{stem}-{g}', Path(name))
                batches += a
                jobs += b
        folder = live / f'donors-{g}'
        # The physical executable requires a fresh output directory per call.
        for r in read(folder / 'donors.tsv'):
            with TemporaryDirectory() as name:
                donor(tool, folder / 'donor' / r['source'] / 'start.pb', Path(name)/'replay', r)
                calls += 1
    print('T29 native batches, charts and donations', batches, jobs, calls, flush=True)


def replay(root, live, audit):
    from t29_live_report import summarize
    with TemporaryDirectory() as name:
        dest = Path(name)
        if audit:
            forecast.freeze(root, live, dest, True)
            measure.collect(root, live, dest, True)
        summarize(live, dest)
        for p in dest.iterdir():
            check(digest(p) == digest(live / p.name), 'numerical replay '+p.name)
    with TemporaryDirectory() as name:
        dest = Path(name)
        exchange.build(live, root, dest)
        checkpins(dest, live.parent / 'exchange/tables.sha256')
    tiny()
    if audit:
        native(root, live)


def finish(root, live, mode):
    from t29_live_report import summarize, PUBLISH
    verify(root, live)
    for pin in ('continuation.sha256', 'raw.sha256'):
        checkpins(live, live / pin)
    if mode == 'native':
        native(root, live)
        return
    folder = live.parent / 'exchange'
    if mode in ('run', 'continue', 'report'):
        summarize(live, live)
        folder.mkdir(exist_ok=True)
        exchange.build(live, root, folder)
        founders.seal(folder / 'tables.sha256', manifest(folder, exchange.FILES))
        founders.seal(live / 'release.sha256', manifest(live, PUBLISH))
    checkpins(live, live / 'release.sha256')
    checkpins(folder, folder / 'tables.sha256')
    if mode == 'publish':
        TABLES.mkdir(parents=True, exist_ok=True)
        for f in PUBLISH:
            copyfile(live / f, TABLES / f)
        copyfile(folder / exchange.FILES[0], TABLES / exchange.FILES[0])
        (TABLES / ARCHIVE).write_text(manifest(live, PINS))
    if mode in ('check', 'publish', 'audit'):
        checkpins(TABLES, live / 'release.sha256')
        check(manifest(live, PINS) == (TABLES / ARCHIVE).read_text(), 'archive drift')
        check(digest(folder / exchange.FILES[0]) == digest(TABLES / exchange.FILES[0]), 'index drift')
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
        freeze(root, live)
    if a.mode in ('run', 'continue'):
        acquire(root, live)
    if a.mode != 'freeze':
        finish(root, live, a.mode)


if __name__ == '__main__':
    main()
