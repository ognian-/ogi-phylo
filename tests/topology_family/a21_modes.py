"""One-way d10 shared-index forecasts from the signed wave-nine ledger.

No outcome path is an input. Run the separate grade program only after
the forecasts have been sealed. Scores below are heuristic throughout.
"""
from collections import Counter
import csv
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from math import sqrt
from pathlib import Path
import sys

import numpy as np
from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions
from a20_crossprice import Atlas
from a20_separate import UNIT, verify_primal

PREVIOUS = 'larch3-A20-B20.Y4qyDlQF/proof'
METHODS = ('direct', 'primal', 'modes', 'shuffle')
MORE = ('raw', 'capacity', 'support', 'factor')
NULLS = 15
BUDGET = 32
FORMAT = 'parent box piece path method rank event1 event2 event3'


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


class Supports:
    """A signature names the exact ordered options surviving in an event.

    Memoization is by option lists, never by branch address. Restrict
    cache growth when many different signatures arise.
    """
    def __init__(self, atlas):
        self.atlas = atlas
        self.options = []
        self.signatures = {}

    def add(self, choices):
        if choices not in self.signatures:
            self.signatures[choices] = len(self.options)
            self.options.append(choices)
        return self.signatures[choices]

    @lru_cache(maxsize=16384)
    def kills(self, u):
        masks = [self.atlas.kills(x) for x in self.options[u]]
        union, common = 0, masks[0]
        for x in masks:
            union |= x
            common &= x
        return masks, union, common

    @lru_cache(maxsize=500000)
    def project(self, u, v):
        masks, union, common = self.kills(u)
        right = self.options[v]
        # Full and empty support are both unusable as a proper side.
        if any(not x & union for x in right) or all(x & common for x in right):
            return 0
        mask = sum(1 << k for k, forbidden in enumerate(masks)
                   if any(not x & forbidden for x in right))
        return 0 if mask.bit_count() == len(masks) else mask

    @lru_cache(maxsize=131072)
    def compatible(self, u, v):
        return any(not a & b for a in self.kills(u)[0] for b in self.options[v])

    def build(self, cond, point):
        ids, slack = {}, {}
        work = Counter()
        for i, groups in self.atlas.groups.items():
            body, rhs = self.atlas.event(i)
            gap = sum(point.get(x, 0) * t for x, t in body) - UNIT*rhs
            check(gap >= 0, 'unpaid event')
            if gap >= UNIT:
                continue
            work['options'] += len(groups)
            choices = tuple(z for z in groups if not z & cond.drop)
            if choices:
                ids[i] = self.add(choices)
                slack[i] = gap
        work['live'] = len(ids)
        order = sorted(ids, key=lambda x: (slack[x], x))
        work['misses'] = -self.project.cache_info().misses
        for hub in order:
            n = len(self.options[ids[hub]])
            if n < 2:
                continue
            partial = []
            for j in order:
                if slack[hub] + slack[j] >= UNIT:
                    break
                if j == hub:
                    continue
                work['tests'] += 1
                mask = self.project(ids[hub], ids[j])
                if mask:
                    partial.append((j, mask))
            work['sides'] += len(partial)
            work['pairs'] += len(partial) * (len(partial)-1)//2
            triples = []
            for a, b in combinations(range(len(partial)), 2):
                i, x = partial[a]
                j, y = partial[b]
                if x & y or slack[i] + slack[j] + slack[hub] >= UNIT:
                    continue
                work['disjoint'] += 1
                if self.compatible(ids[i], ids[j]):
                    triples.append((a, b, tuple(sorted((i, j, hub)))))
            if triples:
                work['orientations'] += len(triples)
                yield hub, n, partial, triples, slack, work
        work['misses'] += self.project.cache_info().misses
        self.last = work


def contrast(n, partial, triples, slack, work):
    # Hub option by neighboring event. Normalize centered columns, then
    # estimate dependence through the two leading option contrasts.
    m = len(partial)
    masks = [mask for _, mask in partial]
    a = np.unpackbits(np.frombuffer(b''.join(mask.to_bytes((n+7)//8, 'little') for mask in masks),
                                   dtype=np.uint8).reshape((m, -1)), axis=1, bitorder='little')[:, :n].T
    z = a - a.mean(axis=0)
    z /= np.linalg.norm(z, axis=0)
    x = z * np.sqrt([1 - slack[j]/UNIT for j, _ in partial])
    u, s, _ = np.linalg.svd(x, full_matrices=False)
    k = min(2, sum(s > 1e-8))
    while k < len(s) and k > 0 and abs(s[k]-s[k-1]) < 1e-9:
        k += 1
    y = u[:, :k].T @ z
    work['svd'] += 1
    work['cells'] += n*m
    work['dimension'] += n*m*min(n, m)
    work['retained'] += k
    for i, j, triple in triples:
        p = masks[i].bit_count()/n
        q = masks[j].bit_count()/n
        # Exact negative correlation of centered columns when disjoint.
        loss = sqrt(p*q/((1.-p)*(1.-q)))
        spectral = float(-(y[:, i] @ y[:, j]))
        yield triple, (loss, spectral, min(p, q), max(p, q), n, m)


def residual(x, y):
    x = (x - x.mean(0)) / np.maximum(x.std(0), 1e-8)
    y = y - y.mean()
    err = y - x @ np.linalg.lstsq(x, y, rcond=1e-9)[0]
    return np.clip(err/max(.05, err.std()), -2., 2.)


def rank(supports, cond, point, parent):
    bank = supports.atlas.b
    strongest = {}
    for hub, n, partial, triples, slack, work in supports.build(cond, point):
        for ids, features in contrast(n, partial, triples, slack, work):
            if ids not in strongest or (features[0], -hub) > (strongest[ids][0], -strongest[ids][-1]):
                strongest[ids] = (*features, hub)
    work = supports.last
    work['offers'] = len(strongest)
    methods = [*METHODS, *MORE, *(f'null{j}' for j in range(1, NULLS))]
    if not strongest:
        return {name: [] for name in methods}, []
    keys = sorted(strongest)
    rows = []
    for ids in keys:
        loss, geom, small, large, n, m, hub = strongest[ids]
        load = Counter()
        for j in ids:
            load.update(dict(supports.atlas.event(j)[0]))
        # Maximum single-row multiplier ignoring all other competing rows.
        # Repeated site demands count repeatedly. This is a ranking feature.
        capacity = min(bank.copies[i]/c for i, c in load.items())
        deficit = 1 - sum(slack[i] for i in ids)/UNIT
        check(deficit > 0 and capacity > 0, 'empty opportunity')
        rows.append((deficit, capacity, loss, small, large, n, m, geom, hub))
    raw = np.array(rows)
    deficit, capacity, loss, small, large, n, m, geom, hubs = raw.T
    primal = deficit*capacity
    direct = primal*(.5+.5*loss)
    x = np.column_stack((deficit, capacity, loss, small, large, np.log(n), np.log(m), primal, direct))
    extra = np.round(residual(x, geom), 8)
    # At most 20 percent adjustment. All nulls redistribute this same
    # correction within local bands of the baseline order.
    score = dict(raw=deficit, capacity=capacity, support=loss, primal=primal,
                 direct=direct, factor=primal*(.5+.5*geom), modes=direct*(1+.1*extra))
    order = np.argsort(-direct, kind='stable')
    for j in range(NULLS):
        rng = np.random.default_rng(20261222 + 97*j + parent)
        perm = np.arange(len(order))
        for band in np.array_split(order, max(1, len(order)//64)):
            perm[band] = rng.permutation(band)
        score['shuffle' if j == 0 else f'null{j}'] = direct*(1+.1*extra[perm])
    def choose(name):
        base = np.round(score[name], 10)
        ranking = np.lexsort((np.arange(len(keys)), -deficit, -base))[:BUDGET]
        return [keys[i] for i in ranking]
    detail = [(parent, *ids, int(hubs[i]), *(f'{x:.10g}' for x in (*rows[i][:-1], extra[i])))
              for i, ids in enumerate(keys)]
    return {name: choose(name) for name in methods}, detail


def main(data, parents, out):
    prev = data/PREVIOUS
    pin(prev/'leaves-9.tsv', 'da9e53ed091b616ba211087ea5bc10023291b181d21ed9533d0007984caef081')
    pin(parents, '9f97de8a6ee4e76bbcea2d107a276d9f754c2145c9a994d94c4ca3a91444ac4a')
    out.mkdir(exist_ok=True, parents=True)
    check(not (out/'lock.tsv').exists() and not (out/'seal.sha256').exists(), 'existing lock')
    panel = ledger(prev, 9)
    ordered = sorted(panel, key=lambda k: (-panel[k][2], k))[:96]
    witnesses = {(int(r['box']),int(r['piece']),r['path']): r['witness'] for r in records(parents)}
    check(sorted(witnesses) == sorted(ordered), 'wrong parents')
    supports = Supports(Atlas(Bank(data)))
    main_rows, other, costs = [], [], []
    meters = 'live options tests misses sides pairs disjoint orientations offers svd cells dimension retained'
    with (out/'features.tsv').open('x') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow('parent i j k hub deficit capacity loss small large options neighbors spectral residual'.split())
        for parent, key in enumerate(ordered, 1):
            cond = Conditions(supports.atlas.b, *panel[key][:2])
            cond.strengthen()
            point = verify_primal(supports.atlas.b, cond, witnesses[key])
            proposed, features = rank(supports, cond, point, parent)
            writer.writerows(features)
            for name, ids in proposed.items():
                target = main_rows if name in METHODS else other
                if not ids:
                    target.append([parent, *key, name, 0, '-', '-', '-'])
                target.extend([parent, *key, name, k, *triple] for k, triple in enumerate(ids, 1))
            costs.append([parent, *key, *(supports.last[x] for x in meters.split())])
            print(parent, len(features), supports.last['misses'], flush=True)
    table(out/'work.tsv', 'parent box piece path ' + meters, costs)
    table(out/'extra.tsv', FORMAT, other)
    table(out/'lock.tsv', FORMAT, main_rows)
    manifest = [(out/f, f) for f in ('lock.tsv','extra.tsv','work.tsv','features.tsv')]
    manifest.extend([(parents, 'proof/parents.tsv'), (prev/'leaves-9.tsv','A20/leaves-9.tsv')])
    for name in ('a21_modes.py','a21_modes_protocol.txt','a19_repack_rows.py','a20_crossprice.py','a20_separate.py'):
        manifest.append((Path(__file__).with_name(name), 'code/'+name))
    with (out/'seal.sha256').open('x') as stream:
        for path, name in manifest:
            print(digest(path), ' '+name, file=stream)
    print('lock', digest(out/'lock.tsv'))
    print('seal', digest(out/'seal.sha256'))


if __name__ == '__main__':
    main(*map(Path,sys.argv[1:]))
