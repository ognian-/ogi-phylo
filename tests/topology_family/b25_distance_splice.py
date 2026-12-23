"""Form exact named products at B24's smallest incompatible mandatory span."""
from collections import defaultdict
from functools import cache
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records


class Chart:
    def __init__(self, path, cut):
        self.masks, self.counts, self.rules, self.index = [], [], [], []
        for i, row in enumerate(records(path)):
            m = int(row['mask'], 16)
            check(i == int(row['state']) and (i == 0 or self.masks[-1] <= m), 'state order')
            arcs = [] if row['children'] == '-' else [
                tuple(map(int, a.split('/'))) for a in row['children'].split(',')]
            check(bool(arcs) == (m.bit_count() > 1), 'invalid tip')
            value = 0 if arcs else 1
            by_split = defaultdict(list)
            for x, y in arcs:
                check(0 <= x < y < i and self.masks[x] < self.masks[y] and
                      self.masks[x] | self.masks[y] == m and not self.masks[x] & self.masks[y], 'arc')
                value += self.counts[x] * self.counts[y]
                by_split[self.masks[x]].append((x, y))
            check(int(row['named_count']) == value, 'wrong count')
            self.masks.append(m)
            self.counts.append(value)
            self.rules.append(arcs)
            self.index.append(by_split)
        check(self.masks[-1] == (1 << 297)-1 and self.masks[-2] != self.masks[-1], 'root')
        self.root = len(self.masks)-1
        self.cut, = [i for i, m in enumerate(self.masks) if m == cut]
        self.inside = self.counts[self.cut]
        self.trees = self.counts[-1]
        # Removing the interior from every derivation should leave a
        # product. Compute the number of exteriors by an independent pass.
        outside = [0]*len(self.masks)
        outside[-1] = 1
        for i in reversed(range(len(outside))):
            check(outside[i] > 0, 'unreachable state')
            for x, y in self.rules[i]:
                outside[x] += self.counts[y]*outside[i]
                outside[y] += self.counts[x]*outside[i]
        self.exteriors = outside[self.cut]
        check(self.inside*self.exteriors == self.trees, 'cut is optional')


def splice(path, outer, inner):
    # Keep state identity even where several states carry the same mask.
    # An outer reference to its compulsory cut redirects to the inner root.
    graphs = [outer, inner]
    rules, masks = {}, {}

    def copy(side, i):
        if side == 0 and i == outer.cut:
            return copy(1, inner.cut)
        name = (side, i)
        if name not in rules:
            masks[name] = graphs[side].masks[i]
            rules[name] = [(copy(side, a), copy(side, b)) for a, b in graphs[side].rules[i]]
        return name

    copy(0, outer.root)
    ids, counts = {}, {}
    rows = []
    for name in sorted(rules, key=lambda v: (masks[v], v)):
        ids[name] = len(ids)
        arcs = rules[name]
        counts[name] = sum(counts[a]*counts[b] for a, b in arcs) if arcs else 1
        children = ','.join(f'{ids[a]}/{ids[b]}' for a, b in arcs) or '-'
        rows.append(dict(state=ids[name], mask=f'{masks[name]:x}',
                         named_count=counts[name], children=children))
    emit(path, rows)
    panel = Chart(path, inner.masks[inner.cut])
    check(panel.exteriors == outer.exteriors and panel.inside == inner.inside,
          'unexplained graft volume')
    return panel


def intersect(a, b):
    # Outside intersections remain well defined even with no common
    # interior. Collapse the cut to a single atom in this second count.
    @cache
    def common(i, j, collapsed):
        check(a.masks[i] == b.masks[j], 'product spans')
        if not a.rules[i] or (collapsed and i == a.cut):
            return 1
        return sum(common(x, u, collapsed)*common(y, v, collapsed) for x, y in a.rules[i]
                   for u, v in b.index[j].get(a.masks[x], ()))

    inside = common(a.cut, b.cut, False)
    exteriors = common(a.root, b.root, True)
    trees = common(a.root, b.root, False)
    check(inside <= min(a.inside, b.inside) and exteriors <= min(a.exteriors, b.exteriors)
          and trees == inside*exteriors, 'product factorization')
    common.cache_clear()
    return dict(inside=inside, exteriors=exteriors, trees=trees)


def run(root, previous, mask):
    cut = int(mask, 16)
    check(cut.bit_count() == 34, 'wrong compulsory cut')
    charts = {'anchor': Chart(root/'2000-22.tsv', cut)}
    for label, name in [('A', '1000-10'), ('B', '2000-14')]:
        donor = Chart(previous/f'{name}.tsv', cut)
        charts[label] = donor
        charts['graft-'+label] = splice(root/f'graft-{label}.tsv', charts['anchor'], donor)
    factors = []
    for i, (name, a) in enumerate(charts.items()):
        for other, b in list(charts.items())[:i+1]:
            row = intersect(a, b)
            if name == other:
                check(row['trees'] == a.trees, 'ambiguous language')
            if name == 'graft-'+other:
                check(row['inside'] == a.inside == b.inside, 'donor interior')
            if other == 'anchor' and name.startswith('graft-'):
                check(row['exteriors'] == a.exteriors == b.exteriors, 'exterior containment')
            factors.append(dict(first=name, second=other, **row))
    emit(root/'factors.tsv', factors)


if __name__ == '__main__':
    run(Path(argv[1]), Path(argv[2]), argv[3])
