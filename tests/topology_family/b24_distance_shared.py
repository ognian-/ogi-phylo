"""Check the disjoint-start witness using only the two named menus."""
from collections import Counter, defaultdict
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records


def cuts(path):
    masks, inside, edges = [], [], []
    choices = defaultdict(set)
    for row in records(path):
        i = len(masks)
        check(int(row['state']) == i, 'unordered chart')
        span = int(row['mask'], 16)
        arc = [] if row['children'] == '-' else [
            tuple(map(int, item.split('/'))) for item in row['children'].split(',')]
        check(bool(arc) == (span.bit_count() > 1), 'wrong tip count')
        value = sum(inside[a]*inside[b] for a, b in arc) if arc else 1
        check(value == int(row['named_count']), 'inside count')
        allowed = choices[span]
        for a,b in arc:
            check(0 <= a < b < i and masks[a] < masks[b] and masks[a] & masks[b] == 0
                  and masks[a] | masks[b] == span, 'invalid child span')
            # Forget every state distinction. One child determines the other.
            allowed.add(masks[a])
        masks.append(span)
        inside.append(value)
        edges.append(arc)
    check(masks[-1] == (1 << 297)-1 and masks[-2] != masks[-1], 'root')
    outside = [0]*len(masks)
    outside[-1] = 1
    support = Counter()
    for i in reversed(range(len(masks))):
        check(outside[i] > 0, 'unreachable state')
        support[masks[i]] += inside[i]*outside[i]
        for a,b in edges[i]:
            outside[a] += inside[b]*outside[i]
            outside[b] += inside[a]*outside[i]
    check(sum(support.values()) == 593*inside[-1], 'marked span total')
    return {m for m,n in support.items() if n == inside[-1]}, choices, inside[-1]


def verify(folder):
    overlap = records(folder/'overlap.tsv')
    first, second = [folder/(r['panel']+'.tsv') for r in overlap]
    left, a, n = cuts(first)
    right, b, m = cuts(second)
    check(left == right and n == int(overlap[0]['trees']) and m == int(overlap[1]['trees']),
          'compulsory spans or counts changed')
    shared = sorted(a.keys() & b.keys())
    possible = {u for u in shared if u.bit_count() == 1}
    for u in shared:
        if any(v in possible and u^v in possible for v in a[u] & b[u]):
            possible.add(u)
    failed = sorted(left-possible, key=lambda u:(u.bit_count(),u))
    check(failed and failed[-1] == (1 << 297)-1 and int(overlap[0]['common_largest']) == 0,
          'disjoint-start check')
    n_new = sum(int(r['new_since_B22']) for r in overlap)
    emit(folder/'union.tsv', [dict(trees=n+m, new_since_B22=n_new, common_B22=n+m-n_new,
                                   mandatory=len(left), shared_spans=len(shared),
                                   shared_feasible=len(possible), failed_mandatory=len(failed))])
    emit(folder/'mandatory.tsv', [dict(tips=u.bit_count(), span=f'{u:x}', first=len(a[u]),
                                      second=len(b[u]), shared=len(a[u]&b[u])) for u in failed])
    u = failed[0]
    witnesses = []
    for v in sorted(a[u] & b[u]):
        check(v not in possible or u^v not in possible, 'unexplained failure')
        witnesses.append(dict(left=f'{v:x}', right=f'{u^v:x}', left_possible=int(v in possible),
                              right_possible=int(u^v in possible)))
    check(bool(witnesses), 'smallest failure no longer has shared splits')
    emit(folder/'witness.tsv',witnesses)


if __name__ == '__main__':
    verify(Path(argv[1]))
