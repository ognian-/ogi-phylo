"""Audit the sealed parent menus and grade at independently acquired children."""
from collections import Counter, defaultdict
from math import comb
from pathlib import Path
from statistics import median
import os
import sys
import time

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT, verify_primal
from a20_allpairs import violated
from a21_modes import PREVIOUS, Supports, digest, METHODS, MORE, NULLS, FORMAT, BUDGET, rank
from a20_coherence import literal

SEAL = '748ef4b462d9e0bff2a1929fe60d1980d617942a01323349d52b7792d307c148'
NULLS_LIST = ('shuffle', *(f'null{j}' for j in range(1, NULLS)))
ALL = (*METHODS, *MORE, *NULLS_LIST[1:])


def validate(data, a21, out):
    pin(out/'seal.sha256', SEAL)
    for line in (out/'seal.sha256').read_text().splitlines():
        sha, tag = line.split()
        group, _, name = tag.rpartition('/')
        paths = {'': out, 'code': Path(__file__).parent, 'proof': a21/'proof', 'A20': data/PREVIOUS}
        pin(paths[group]/name, sha)
    old = ledger(data/PREVIOUS, 9)
    parents = sorted(old, key=lambda k: (-old[k][2], k))[:96]
    candidates = defaultdict(set)
    work = list(records(out/'work.tsv'))
    check(len(work) == 96, 'missing work entries')
    for r in records(out/'features.tsv'):
        p = int(r['parent'])
        ids = tuple(int(r[f]) for f in ('i', 'j', 'k'))
        check(ids not in candidates[p] and tuple(sorted(set(ids))) == ids and int(r['hub']) in ids,
              'invalid opportunity')
        candidates[p].add(ids)
    menus = defaultdict(list)
    for p, r in enumerate(work, 1):
        key = int(r['box']),int(r['piece']),r['path']
        check(int(r['parent']) == p and parents[p-1] == key and int(r['offers']) == len(candidates[p]),
              'parent priority')
    for file in ('lock.tsv','extra.tsv'):
        for r in records(out/file, FORMAT.split()):
            p, k, method = int(r['parent']), int(r['rank']), r['method']
            key = int(r['box']),int(r['piece']),r['path']
            check(1 <= p <= 96 and parents[p-1] == key and method in ALL and
                  (method in METHODS) == (file == 'lock.tsv'), 'changed method')
            ids = tuple(r['event'+str(j)] for j in (1,2,3))
            if k == 0:
                check(ids == ('-',)*3 and not candidates[p] and (p, method) not in menus, 'false dummy')
                menus[p, method] = []
            else:
                triple = tuple(map(int, ids))
                order = menus[p, method]
                check(triple in candidates[p] and triple not in order and len(order)+1 == k, 'changed order')
                order.append(triple)
    check(len(menus) == 96*len(ALL) and all(len(v) == min(BUDGET,len(candidates[p]))
                                            for (p, method), v in menus.items()), 'wrong menu size')
    return old, parents, menus, candidates


def key(r):
    return int(r['box']),int(r['piece']),r['path']


def select(parent, current, previous):
    if parent in current:
        check(current[parent] == previous[parent], 'altered stationary parent')
        return parent
    descendants = [k for k in current if k[:2] == parent[:2] and k[2].rpartition('.')[0] == parent[2]]
    return min(descendants, key=lambda k: (-current[k][2], k), default=None)


def row_gaps(atlas, point):
    out = {}
    for i in atlas.groups:
        body, rhs = atlas.event(i)
        out[i] = sum(point.get(x, 0) * t for x, t in body) - UNIT*rhs
    return out


class Origin:
    """Why was this future hub conflict unavailable in the parent?

    Removing options can destroy a joint realization. A different LP
    point can independently move the same valid row into violation.
    """
    def __init__(self, supports, cond, point):
        self.supports = supports
        self.drop = cond.drop
        self.index = {}
        self.gaps = row_gaps(supports.atlas, point)

    def options(self, i):
        if i not in self.index:
            choices = tuple(z for z in self.supports.atlas.groups[i] if not z & self.drop)
            check(choices, 'missing ancestral option')
            self.index[i] = self.supports.add(choices)
        return self.index[i]

    def disjoint(self, ids):
        for i, j, k in ((0,1,2), (1,0,2), (2,1,0)):
            a = self.supports.project(ids[i], ids[j])
            if not a:
                continue
            b = self.supports.project(ids[i], ids[k])
            if b and not b & a:
                return True
        return False

    def joined(self, ids):
        options = self.supports.options
        a, b, c = sorted((options[i] for i in ids), key=len)
        kill = self.supports.atlas.kills
        for x in a:
            bad = kill(x)
            pairs = [z for z in c if not z & bad]
            for y in b:
                if not y & bad:
                    other = kill(y)
                    if any(not z & other for z in pairs):
                        return True
        return False

    def classify(self, ids):
        owing = sum(self.gaps[i] for i in ids) < UNIT
        idx = [self.options(i) for i in ids]
        # All three binary compatibilities were present at the child.
        if self.disjoint(idx):
            return 'in_bank' if owing else 'reprice'
        kind = 'joined' if self.joined(idx) else 'hidden'
        return kind if owing else kind + '_reprice'


def effects(supports, cond, point, origin, bank, parent=1):
    """Complete hub-supported counterexamples for this all-pair witness."""
    hits = {}
    work = Counter()
    gap = row_gaps(supports.atlas, point)
    reranked, detail = rank(supports, cond, point, parent)
    for row in detail:
        ids = row[1:4]
        weight = UNIT-sum(gap[i] for i in ids)
        check(weight > 0, 'nonviolation')
        typ = origin.classify(ids)
        check((ids in bank) == (typ == 'in_bank'), 'incorrect or incomplete parent acquisition')
        hits[ids] = weight
        work[typ] += 1
    # In a descendant, an old disjoint support may shrink to the empty
    # set. A positive deficit on a point satisfying every pair rules out
    # both unary impossibility and empty binary support. The same hub
    # therefore still witnesses the conflict. Test both implications.
    positive = {ids for ids in bank if sum(gap[i] for i in ids) < UNIT}
    check(positive == (bank & hits.keys()), 'lost an inherited violation')
    return hits, work, reranked


def selective(menus, parent, budget, hits):
    ref = set(menus[parent, 'direct'][:budget])
    row = {}
    for method in ALL:
        pick = menus[parent, method][:budget]
        selected = set(pick)
        selected_hits = [hits.get(i, 0) for i in pick]
        row[method] = dict(offers=len(pick), any=int(any(selected_hits)), hits=sum(v > 0 for v in selected_hits),
                           total=sum(selected_hits), peak=max(selected_hits, default=0),
                           swaps=len(selected-ref), extra=len((selected-ref)&hits.keys()),
                           lost=len((ref-selected)&hits.keys()))
    return row


def sign(values):
    w = sum(v > 0 for v in values)
    l = sum(v < 0 for v in values)
    n = w+l
    return w, l, len(values)-n, f'{min(1., 2*sum(comb(n,k) for k in range(min(w,l)+1))/2**n):.6g}'


def report(out, results, boxes, masses, audit):
    summary, controls, raw = [], [], []
    for (cohort,budget), panel in sorted(results.items()):
        total = sum(masses[p] for p in panel)
        for method in ALL:
            arm = [v[method] for v in panel.values()]
            sumcost = Counter()
            for item in arm:
                sumcost.update(item)
            weighted = sum(masses[p]*v[method]['hits'] for p,v in panel.items())
            summary.append([cohort,budget,method,len(arm),*(sumcost[k] for k in
                             ('offers','any','hits','total','peak','swaps','extra','lost')), f'{weighted/total:.8g}'])
        for metric in ('hits','any','total','peak'):
            h = Counter()
            for p, r in panel.items():
                h[boxes[p]] += r['modes'][metric]-r['direct'][metric]
            diffs = [r['modes'][metric]-r['direct'][metric] for r in panel.values()]
            def aggregate(method):
                return sum(r[method][metric] for r in panel.values())
            nulls = [aggregate(n) for n in NULLS_LIST]
            val = aggregate('modes')
            controls.append([cohort,budget,metric,aggregate('direct'),val,*sign(diffs),*sign(h.values()),
                             min(nulls),median(nulls),max(nulls),sum(v >= val for v in nulls),NULLS])
        if cohort == 'all':
            for p,r in panel.items():
                for method in (*METHODS,*MORE):
                    raw.append([p,budget,method,*r[method].values()])
    table(out/'d10-modes-coverage.tsv',
          'parent box piece path moved bank future in_bank reprice joined joined_reprice hidden hidden_reprice '
          'future_deficit bank_deficit scans misses disjoint', audit)
    table(out/'d10-modes-summary.tsv',
          'cohort budget method parents offers any hits deficit_1e9 peak_sum_1e9 swaps extra lost weighted_hits', summary)
    table(out/'d10-modes-controls.tsv',
          'cohort budget metric direct modes wins losses ties sign_p boxes_w boxes_l boxes_t box_sign_p '
          'shuffle_min shuffle_median shuffle_max shuffle_ge shuffles', controls)
    table(out/'d10-modes-ranks.tsv',
          'parent budget method offers any hits deficit_1e9 peak_1e9 swaps extra lost', raw)


def checkpoints(path, selected):
    """Optionally consume completed price receipts during the live run.

    The producer writes its canonical short ledger at the end. Require
    identical records before emitting results in either mode.
    """
    columns = 'parent box piece path strict witness'.split()
    def wait():
        check(time.monotonic() < deadline, 'producer timeout')
        time.sleep(2)
    if not os.environ.get('A21_STREAM'):
        completed = list(records(path, columns))
        check([(int(r['parent']),key(r)) for r in completed] == list(selected.items()), 'wrong child assignment')
        yield from completed
        return
    deadline = time.monotonic() + 1200
    source = path.with_name('control-prices.tsv')
    saved = []
    with source.open() as stream:
        fields = stream.readline().rstrip().split('\t')
        for p,k in selected.items():
            offset = stream.tell()
            while True:
                row = stream.readline()
                if row.endswith('\n'):
                    break
                wait()
                stream.seek(offset)
            raw = dict(zip(fields, row.rstrip().split('\t'), strict=True))
            check(int(raw['parent']) == p and key(raw)==k and raw['stage']=='pairs', 'wrong control price')
            saved.append({c:raw[c] for c in columns})
            yield saved[-1]
    while not path.exists() or path.read_bytes().count(b'\n') < len(saved)+1:
        wait()
    check(list(records(path, columns)) == saved, 'control ledger drift')


def grade(data, a21, out, old, parents, menus, candidates):
    new = ledger(a21/'proof', 10)
    path = a21/'forecast/control.tsv'
    selected = {i: k for i,parent in enumerate(parents, 1) if (k := select(parent, new, old)) is not None}
    witnesses = {key(r): parse_terms(r['witness']) for r in records(a21/'proof/parents.tsv')}
    atlas = Atlas(Bank(data))
    supports = Supports(atlas)
    panel, boxes, masses, audit, exploratory = defaultdict(dict), {}, {}, [], []
    info = ('in_bank', 'reprice', 'joined', 'joined_reprice', 'hidden', 'hidden_reprice')
    for r in checkpoints(path, selected):
        if r['strict'] == '1':
            check(r['witness'] == '-', 'strict all-pair point')
            continue
        p = int(r['parent'])
        before, k = parents[p-1], key(r)
        check(old[before][0] <= new[k][0] and old[before][1] <= new[k][1], 'non-nested signs')
        cond = Conditions(atlas.b, *new[k][:2])
        cond.strengthen()
        point = verify_primal(atlas.b, cond, r['witness'])
        check(not violated(atlas, cond, point), 'violates a pair')
        origin = Origin(supports, Conditions(atlas.b, *old[before][:2]), witnesses[before])
        hits, groups, reranked = effects(supports, cond, point, origin, candidates[p], p)
        # Secondary diagnostic, acquired only after the control witness.
        # These choices are never used as forecasts.
        checked = set()
        for method in ('direct', 'modes'):
            offers = reranked[method]
            if not offers:
                exploratory.append([p, *k, method, 0, '-', '-', '-'])
            for index, ids in enumerate(offers, 1):
                if ids not in checked:
                    literal(atlas, cond, ids)
                    checked.add(ids)
                exploratory.append([p, *k, method, index, *ids])
        inherited = sum(v for ids,v in hits.items() if ids in candidates[p])
        work = supports.last
        audit.append([p,*k,int(k != before),len(candidates[p]),len(hits),*(groups[x] for x in info),
                      sum(hits.values()), inherited, work['tests'], work['misses'], work['disjoint']])
        for budget in (8,32):
            outcome = selective(menus, p, budget, hits)
            panel['all',budget][p] = outcome
            panel['changed' if k != before else 'stationary',budget][p] = outcome
        boxes[p], masses[p] = k[0], new[k][2]
        print('graded', p, groups['in_bank'], len(hits), flush=True)
    report(out, panel, boxes, masses, audit)
    table(out/'after.tsv', FORMAT, exploratory)
    inputs = (a21/'proof/leaves-10.tsv', path)
    files = [out/f'd10-modes-{name}.tsv' for name in ('controls','coverage','ranks','summary')]
    with (out/'results.sha256').open('w') as stream:
        for path in inputs:
            print(digest(path), ' '+str(path.relative_to(a21)), file=stream)
        for path in [out/'after.tsv', *files]:
            print(digest(path), ' modes/'+path.name, file=stream)


if __name__ == '__main__':
    source = tuple(map(Path,sys.argv[2:]))
    sealed = validate(*source)
    if sys.argv[1] == 'grade':
        grade(*source, *sealed)
    else:
        check(sys.argv[1] == 'check', 'unknown task')
        print('validated 96 sealed menus')
