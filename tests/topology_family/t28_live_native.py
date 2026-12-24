"""Reissue all native T28 calls with a fresh receipt path for every batch."""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import sys

from a15_founder import check
from a15_founder_native import read
from t22_replay import receipts
from t25_replay import donor
from t25_response_acquire import checkpins
from t28_live import verify
from t28_live_open import BINARY, GROUPS


def group(args):
    tool, live, g = args
    n = k = calls = 0
    for stage in ('screen', 'donors'):
        with TemporaryDirectory() as name:
            a, b = receipts(tool, live / f'{stage}-{g}', Path(name))
            n += a
            k += b
    folder = live / f'donors-{g}'
    with TemporaryDirectory() as name:
        for r in read(folder / 'donors.tsv'):
            donor(tool, folder / 'donor' / r['source'] / 'start.pb', Path(name)/str(calls), r)
            calls += 1
    print('T28 native', g, n, k, calls, flush=True)
    return n, k, calls


if __name__ == '__main__':
    live, root = (Path(s).resolve() for s in sys.argv[1:])
    verify(root, live)
    checkpins(live, live / 'raw.sha256')
    workers = int(os.environ.get('T28_LIVE_WORKERS', '2'))
    check(1 <= workers <= 2, 'worker limit')
    with ProcessPoolExecutor(max_workers=workers) as pool:
        jobs = ((root / BINARY, live, g) for g in range(GROUPS))
        tally = list(pool.map(group, jobs))
    print('verified T28 batches, charts and donations',
          *(sum(c) for c in zip(*tally, strict=True)))
