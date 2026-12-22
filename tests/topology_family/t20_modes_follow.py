"""Descriptive equal-slot, equal-price volume contrasts on live T20 actions.

At +8 the active founders can differ between arms after adoption. A count
difference there involves a different eligible family. Do not interpret it
as inclusion-exclusion support.
"""
import csv
from math import log2
from pathlib import Path
import sys


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def compare(archive, work):
    indices = {(r['case'], r['method']): r for r in rows(archive/'held/runs.tsv') if r['arm'] == 'both'}
    orders = {(r['case'], r['method']): (r['a'], r['b']) for r in rows(archive/'held/actions.tsv')}
    selected = rows(work/'forecast.tsv')
    if len({(r['case'], r['method']) for r in selected}) != 96:
        raise ValueError('bad forecast count')
    result = []
    for method in sorted({r['method'] for r in selected}):
        matches = []
        for r in selected:
            if r['method'] != method:
                continue
            key = r['case'], method
            a, b = indices[key], indices[r['case'], 'matched-' + method]
            if orders[key] != (r['a'], r['b']) or a['slots'] != b['slots']:
                raise ValueError('action changed')
            matches.append((a, b))
        if len(matches) != 24:
            raise ValueError('forecast drift')
        for stage, count in (('early', 'first_count'), ('late', 'second_count')):
            score = [int(b[stage]) - int(a[stage]) for a, b in matches]
            tied = [(int(a[count]), int(b[count])) for a, b in matches if a[stage] == b[stage]]
            result.append([method, stage, sum(score), len(tied), sum(u > v for u, v in tied),
                           sum(u < v for u, v in tied), '%.7f' % sum(log2(u / v) for u, v in tied)])
    with (work/'t20-modes-follow.tsv').open('x') as out:
        print('method stage points ties more fewer log2ratio'.replace(' ', '\t'), file=out)
        for row in result:
            print(*row, sep='\t', file=out)


if __name__ == '__main__':
    compare(*map(Path, sys.argv[1:]))
