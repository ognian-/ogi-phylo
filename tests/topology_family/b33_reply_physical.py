"""Recount the paid joint branch from d10 productions and distinct tree masks."""
import csv
import gzip
from pathlib import Path
import sys

from b29_reply_verify import emit, rows
from b32_reply_physical import PHYSICAL, Physical, recount


def vectors(output):
    with gzip.open(output/'vectors.tsv.gz', 'rt') as f:
        yield from csv.DictReader(f, delimiter='\t')


def audit(work):
    output = work/'B33'
    receipt, = [r for r in rows(output/'flow.tsv') if r['stage'] == 'joint']
    assert receipt['from'] == 'start'
    grants = [int(r[k]) for r in rows(output/'basket.tsv') if r['stage'] == 'joint'
              for k in ('l0', 'u0', 'l1', 'u1')]
    rights = set(grants)
    assert len(rights) == len(grants) == int(receipt['added'])
    board = {}

    def vector(v):
        return tuple(map(int, v.split(',')))

    def split(t):
        return {int(k): vector(v) for k, v in (s.split(':') for s in t.split('|') if s)}

    for r in vectors(output):
        if r['stage'] == 'joint':
            assert r['middle'] not in board
            board[r['middle']] = Physical((vector(r['inside']), vector(r['outside'])),
                                          split(r['lower']), split(r['upper']))
        elif board:
            break
    assert board
    q = recount(work.parent/'enrichment', rights, int(receipt['new']), int(receipt['active']), board)
    emit(work/'reply-physical.tsv', PHYSICAL, [q], False)
    print('Independent physical recount checked', q[4], 'live menus and', q[7], 'role placements', flush=True)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    csv.field_size_limit(2**22)
    audit(Path(sys.argv[1]))
