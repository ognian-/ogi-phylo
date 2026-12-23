"""Rank nested d10 panel enlargements by exact additional named coverage."""
from collections import defaultdict
from pathlib import Path
from sys import argv
from types import SimpleNamespace

from b20_distance_report import check, emit, one, records
from b24_distance_shared import cuts
from b25_distance_splice import Chart, intersect, splice

PUB = Path(__file__).resolve().parents[2]/'publication'


def rows(path):
    with path.open() as stream:
        check(next(stream).rstrip() == 'state\tmask\tnamed_count\tchildren', 'chart header')
        for line in stream:
            i, m, n, r = line.split('\t')
            yield int(i), int(m, 16), int(n), r.rstrip()


def menus(source, anchor, out):
    # All maximal, properly enlarging, single-state cuts through 34 tips.
    mandatory, _, _ = cuts(anchor)
    counts, available = defaultdict(list), defaultdict(list)
    for path, dest in [(anchor, counts), (source, available)]:
        for i, m, n, _ in rows(path):
            if m in mandatory:
                dest[m].append((i, n))
    candidates = [m for m in mandatory if m.bit_count() <= 34 and
                  len(counts[m]) == len(available[m]) == 1 and counts[m][0][1] < available[m][0][1]]
    maximal = sorted(m for m in candidates if not any(m != u and m & u == m for u in candidates))
    maximal.sort(key=int.bit_count)
    check([m.bit_count() for m in maximal] == [10, 26, 34] and
          all(not (m & n) for m in maximal for n in maximal if m != n), 'cut selection')
    emit(out/'cuts-selected.tsv',
         [dict(tips=m.bit_count(), mask=f'{m:x}', old_inside=counts[m][0][1],
               full_inside=available[m][0][1], maximal=int(m in maximal))
          for m in sorted(candidates, key=lambda a: (a.bit_count(), a))])
    data = {m: SimpleNamespace(masks={}, rules={}, cut=available[m][0][0], inside=available[m][0][1])
            for m in maximal}
    for i, mask, _, rule in rows(source):
        if mask > max(maximal):
            break
        for m, d in data.items():
            if mask & m == mask:
                d.masks[i] = mask
                d.rules[i] = ([tuple(map(int, p.split('/'))) for p in rule.split(',')]
                              if rule != '-' else [])
                break
    return data


def run(out, source, prev, older):
    anchor = prev/'2000-22.tsv'
    data = menus(source, anchor, out)
    cut, = [v for v in data if v.bit_count() == 34]
    old = {'X': Chart(anchor, cut), 'A': Chart(older/'1000-10.tsv', cut),
           'B': Chart(older/'2000-14.tsv', cut), 'GA': Chart(prev/'graft-A.tsv', cut),
           'GB': Chart(prev/'graft-B.tsv', cut)}
    names = {m: m.bit_count() for m in data}
    old_total = one(PUB/'A25-B25/d10-distance-union.tsv')['trees']
    a, b, x = [old[k].trees for k in ('A', 'B', 'X')]
    bx = intersect(old['B'], old['X'])['trees']
    xgb = intersect(old['X'], old['GB'])['trees']
    check(intersect(old['A'], old['B'])['trees'] == 0 and
          intersect(old['A'], old['X'])['inside'] == 0 and
          intersect(old['A'], old['GA'])['exteriors'] == 0, 'old disjointness')
    candidates, path = [], anchor
    active = set()
    while len(active) < len(data):
        current = []
        for m in data.keys()-active:
            suffix = '-'.join(map(str, sorted(names[v] for v in active | {m})))
            output = out/f'panel-{suffix}.tsv'
            earlier = Chart(path, m)
            widened = splice(output, earlier, data[m])
            check(intersect(earlier, widened)['trees'] == earlier.trees, 'nonmonotone graft')
            panel = widened if m == cut else Chart(output, cut)
            products = {k: intersect(panel, v) for k, v in old.items()}
            co = {k: r['trees'] for k, r in products.items()}
            check(co['X'] == x, 'anchor missing')
            if cut in active | {m}:
                # The new panel covers both old grafts and X. Only A and
                # B outside this panel remain. Those two are disjoint.
                check(co['GA'] == old['GA'].trees and co['GB'] == old['GB'].trees,
                      'old graft missing')
                union = panel.trees + a + b - co['A'] - co['B']
            else:
                # Same 34-tip interior as X, so neither A nor GA can
                # meet this panel, and its GB intersection lies inside X.
                check(products['X']['inside'] == panel.inside == old['X'].inside and
                      co['A'] == co['GA'] == 0 and co['GB'] == xgb, 'unaccounted overlap')
                union = old_total + panel.trees - x - co['B'] + bx
            before = old_total if not active else next(v['union'] for v in reversed(candidates)
                                                       if v['selected'])
            row = dict(step=len(active)+1, panel=suffix, tips=names[m], states=len(panel.rules),
                       rules=sum(map(len, panel.rules)), trees=panel.trees,
                       **{'with_'+k: v for k, v in co.items()}, union=union,
                       added=union-before, selected=0)
            check(0 <= row['added'] <= panel.trees and union >= max(old_total, panel.trees),
                  'bad coverage')
            current.append((row, m, output))
        current.sort(key=lambda t: (-t[0]['added'], t[0]['panel']))
        chosen, m, path = current[0]
        chosen['selected'] = 1
        active.add(m)
        candidates.extend(r for r, _, _ in current)
    emit(out/'panels.tsv', candidates)


if __name__ == '__main__':
    run(*map(Path, argv[1:]))
