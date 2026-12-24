"""Reopen the small compulsory cuts, then select optional grafts by gain."""
from collections import defaultdict
from pathlib import Path
from sys import argv
from types import SimpleNamespace

from b20_distance_report import check, emit, records
from b24_distance_shared import cuts
from b25_distance_splice import Chart, intersect, splice
from b26_distance_panels import rows


def small(anchor, source, out):
    mandatory, _, root = cuts(anchor)
    a, b = defaultdict(list), defaultdict(list)
    for path, dest in [(anchor, a), (source, b)]:
        for i, mask, n, _ in rows(path):
            if mask in mandatory:
                dest[mask].append((i, n))
    eligible = sorted((m for m in mandatory if len(a[m]) == len(b[m]) == 1
                       and a[m][0][1] < b[m][0][1]), key=lambda m: (m.bit_count(), m))
    # In a nested chain with equal gains take the smallest cut. Check
    # after each graft that we really retained all of the earlier starts.
    keep = []
    for m in eligible:
        if m.bit_count() > 34:
            continue
        if any((u & m) == u and b[u][0][1]*a[m][0][1] == b[m][0][1]*a[u][0][1] for u in keep):
            continue
        keep.append(m)
    check([m.bit_count() for m in keep] == [17, 34] and not keep[0] & keep[1], 'small cuts')
    emit(out/'mandatory.tsv',
         [dict(tips=m.bit_count(), mask=f'{m:x}', old=a[m][0][1], full=b[m][0][1],
               gain=(b[m][0][1]-a[m][0][1])*(root//a[m][0][1]), selected=int(m in keep))
          for m in eligible])
    data = {m: SimpleNamespace(masks={}, rules={}, cut=b[m][0][0], inside=b[m][0][1]) for m in keep}
    for i, mask, _, rule in rows(source):
        if mask > max(keep):
            break
        for m, target in data.items():
            if mask & m == mask:
                target.masks[i] = mask
                target.rules[i] = ([tuple(map(int, p.split('/'))) for p in rule.split(',')]
                                   if rule != '-' else [])
                break
    for m in keep:
        earlier = Chart(anchor, m)
        anchor = out/f'panel-{m.bit_count()}.tsv'
        wider = splice(anchor, earlier, data[m])
        check(intersect(earlier, wider)['trees'] == earlier.trees, 'nonmonotone graft')


def select(out):
    candidates = records(out/'candidates.tsv')
    picks = []
    for bound in (26, 34, 70, 84, 167):
        options = [v for v in candidates if int(v['tips']) <= bound
                   and int(v['mandatory_state']) == (bound == 167)]
        check(options, 'empty shortlist')
        first = max(options, key=lambda v: int(v['gain']))
        picks.append(dict(limit=bound, options=len(options), **first))
    check(len({v['state'] for v in picks}) == len(picks), 'overlapping proposals')
    emit(out/'picks.tsv', picks)
    for v in picks:
        print(v['state'], v['image'])


if __name__ == '__main__':
    if argv[1] == 'small':
        small(*map(Path, argv[2:]))
    elif argv[1] == 'select':
        select(Path(argv[2]))
    else:
        raise ValueError('bad stage')
