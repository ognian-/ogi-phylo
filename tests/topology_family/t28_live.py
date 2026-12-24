"""Prospective two-probe lock, branch evolution and replay of the live T28 panel."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory
import os

from a15_founder import check
from a15_founder_native import digest, read
from t22_replay import receipts
from t25_replay import donor
from t25_response_acquire import checkpins
from t28_founders import manifest, probe_lock
from t28_live_freeze import freeze
from t28_live_labels import HEADERS, collect
from t28_live_open import BINARY, GROUPS, HERE, TOOL, freeze_screen
from t28_live_small import test

POLICIES = ('t28_live.py t28_live.sh t28_live_protocol.txt t28_live_forecast.py t28_live_freeze.py '
            't28_live_open.py t28_live_run.py t28_live_labels.py t28_live_small.py '
            't28_founders.py t26_live.py t26_response_core.py t27_response_hazard.py '
            't24_predict.py t22_audit.py t21_live.py t21_acquire.py t20_live.py t19_replan.py '
            't19_native.py t18_policy.py a15_founder.py b26_block.py b27_block_delta.py '
            't25_response_scale.py').split()
TABLES = HERE.parents[1] / 'publication/A28-B28'
LOCK = 't28-founder-probes.sha256'
FROZEN = ['t28-live-' + s + '.tsv' for s in ('groups', 'offers', 'forecasts', 'selected')]
PINS = ['policies.sha256', 'inputs.sha256', 'prospective.sha256',
        'continuation.sha256', 'raw.sha256', 'tables.sha256']


def seal(path, text):
    with path.open('x') as out:
        out.write(text)


def inputs(root, live):
    from t27_response_frame import OLD
    folder = live.parent / 'temporal'
    check(probe_lock(folder) == (folder / LOCK).read_text(), 'founder prefix changed')
    check(digest(root / BINARY) == TOOL, 'wrong TBR executable')
    files = [BINARY]
    for sub, labels in [('temporal', 'response/labels.json'),
                        ('confirmation', 'response/confirmation/outcomes.json')]:
        files.append(f'{OLD}/{labels}')
        files.extend(f'{OLD}/{sub}/open-{g}/runs.tsv' for g in range(GROUPS))
    return manifest(root, files)


def prospective(live):
    names = [*FROZEN, 'policies.sha256', 'inputs.sha256', '../temporal/' + LOCK]
    names.extend(p.relative_to(live) for p in live.glob('screen-*/native/*'))
    return manifest(live, names)


def verify(root, live):
    check(manifest(HERE, POLICIES) == (live / 'policies.sha256').read_text(), 'policy drift')
    check(inputs(root, live) == (live / 'inputs.sha256').read_text(), 'history drift')
    check(prospective(live) == (live / 'prospective.sha256').read_text(), 'forecast drift')


def lock(root, live, pool):
    check(not live.exists() or not any(live.iterdir()), 'need empty live archive')
    live.mkdir(parents=True, exist_ok=True)
    seal(live / 'policies.sha256', manifest(HERE, POLICIES))
    seal(live / 'inputs.sha256', inputs(root, live))
    freeze_screen(root, live, pool)
    freeze(root, live, pool, live)
    check(not any(live.glob('donors-*')), 'premature live continuation')
    seal(live / 'prospective.sha256', prospective(live))
    verify(root, live)
    print('T28 prospective lock', digest(live / 'prospective.sha256'), flush=True)


def continue_live(root, live, pool):
    verify(root, live)
    check(not any(live.glob('donors-*')), 'continuation already present')
    seal(live / 'continuation.sha256', manifest(live, ['prospective.sha256']))
    collect(pool, root, live, live, False)
    verify(root, live)
    # Pin every measurement used by a replay. Native engine progress logs
    # and wall-clock measurements are deliberately outside the comparison.
    records = [p.relative_to(live) for p in live.glob('donors-*/**/*')
               if p.is_file() and (p.suffix in ('.in', '.tsv') and
                                   (p.parent.name == 'native' or p.parent.parent == live)
                                   or p.name in ('start.pb', 'witness.pb'))]
    records.extend('t28-live-' + name + '.tsv' for name in HEADERS)
    seal(live / 'raw.sha256', manifest(live, records))


def native(args):
    tool, live, g = args
    n = k = calls = 0
    with TemporaryDirectory() as name:
        tmp = Path(name)
        for stage in ('screen', 'donors'):
            a, b = receipts(tool, live / f'{stage}-{g}', tmp)
            n += a
            k += b
        folder = live / f'donors-{g}'
        for r in read(folder / 'donors.tsv'):
            donor(tool, folder / 'donor' / r['source'] / 'start.pb', tmp / str(calls), r)
            calls += 1
    print('T28 native', g, n, k, calls, flush=True)
    return n, k, calls


def finish(root, live, mode):
    from t28_live_report import summarize, PUBLISH
    verify(root, live)
    for pin in ('continuation.sha256', 'raw.sha256'):
        checkpins(live, live / pin)
    if mode in ('run', 'continue', 'report'):
        summarize(live, live)
        seal(live / 'tables.sha256', manifest(live, PUBLISH))
    check((live / 'tables.sha256').read_text() == manifest(live, PUBLISH), 'table drift')
    if mode in ('check', 'publish', 'audit'):
        with TemporaryDirectory() as name:
            dest = Path(name)
            summarize(live, dest)
            for s in dest.iterdir():
                check(digest(s) == digest(live / s.name), 'summary replay ' + s.name)
        if mode == 'publish':
            TABLES.mkdir(parents=True, exist_ok=True)
            for name in PUBLISH:
                copyfile(live / name, TABLES / name)
            (TABLES / 't28-live-archive.sha256').write_text(manifest(live, PINS))
        if mode != 'audit':
            check(manifest(live, PINS) == (TABLES / 't28-live-archive.sha256').read_text(),
                  'published receipt drift')
            checkpins(TABLES, live / 'tables.sha256')
        test()


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('run', 'freeze', 'continue', 'report', 'audit',
                                         'native', 'publish', 'check'))
    parser.add_argument('live', type=Path)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    root, live, mode = args.root.resolve(), args.live.resolve(), args.mode
    check(live.name == 'live', 'expected archive ending /live')
    workers = int(os.environ.get('T28_LIVE_WORKERS', '2'))
    check(1 <= workers <= 2, 'worker limit')
    with ProcessPoolExecutor(max_workers=workers) as pool:
        if mode in ('run', 'freeze'):
            lock(root, live, pool)
            if mode == 'freeze':
                return
        if mode in ('run', 'continue'):
            continue_live(root, live, pool)
        if mode == 'native':
            verify(root, live)
            jobs = ((root / BINARY, live, g) for g in range(GROUPS))
            tally = list(pool.map(native, jobs))
            print('verified T28 batches, charts and donations',
                  *(sum(c) for c in zip(*tally, strict=True)))
            return
        if mode == 'audit':
            verify(root, live)
            with TemporaryDirectory() as name:
                dest = Path(name)
                freeze_screen(root, live, pool, dest)
                freeze(root, live, pool, dest)
                collect(pool, root, live, dest, True)
                for s in dest.iterdir():
                    check(digest(s) == digest(live / s.name), 'live replay ' + s.name)
    finish(root, live, mode)


if __name__ == '__main__':
    main()
