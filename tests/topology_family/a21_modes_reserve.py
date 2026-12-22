"""Retrospective reserve thresholds for the separately priced child rerank.

These diagnostics never feed the parent forecasts. A cost threshold identifies
which future decisions it could include. It cannot say which candidates would
have been selected without the later observations.
"""
from collections import Counter, defaultdict
from pathlib import Path
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_crossprice import Atlas
from a21_modes import PREVIOUS, Supports, UNIT
from a21_modes_grade import Origin, key, row_gaps

AFTER = 'c9f3bf0eefd07181d4edc3cceb7691e4069e5d1060d083312f4553f7c253ca48'
POLICIES = ('direct','modes')
THRESHOLDS = (1,1.05,1.10,1.25,1.50,2,3)


class Wider:
    """Proxy event for generating a superset at slack threshold 3/2."""
    def __init__(self, atlas):
        self.groups, self.kills = atlas.groups, atlas.kills

    def event(self, i):
        return ((i,1),),0


def cost(data, a21, out):
    pin(out/'after.tsv', AFTER)
    atlas = Atlas(Bank(data))
    parents = ledger(data/PREVIOUS, 9)
    anchors = sorted(parents, key=lambda k: (-parents[k][2], k))[:96]
    signed = {key(r): parse_terms(r['witness']) for r in records(a21/'proof/parents.tsv')}
    original = {int(r['parent']):int(r['offers']) for r in records(out/'work.tsv')}
    supports = Supports(Wider(atlas))
    check(len(signed)==len(anchors)==len(original)==96, 'parent coverage')
    expected = defaultdict(set)
    for r in records(out/'reserve.tsv'):
        if int(r['prior_gap'])*2 < 3*UNIT and r['status'] in ('in_bank','reprice'):
            expected[int(r['parent'])].add(tuple(int(r[i]) for i in ('i','j','k')))
    rows = []
    for p, k in enumerate(anchors,1):
        cond = Conditions(atlas.b,*parents[k][:2])
        cond.strengthen()
        gap = row_gaps(atlas,signed[k])
        check(min(gap.values()) >= 0,'negative slack')
        # If the sum is below 1.5, the sum of these rounded-down
        # surrogates is strictly below one. Check the original integers
        # again so the superset never introduces a boundary offer.
        surrogate = {i:2*v//3 for i,v in gap.items()}
        events = {}
        for _,_,_,triples,_,_ in supports.build(cond,surrogate):
            for _,_,ids in triples:
                v = sum(gap[i] for i in ids)
                if 2*v < 3*UNIT:
                    events[ids] = v
        counts = [sum(v < round(UNIT*t) for v in events.values()) for t in THRESHOLDS[:5]]
        check(original[p] == counts[0] and expected[p] <= events.keys(), 'reserve costs differ')
        work = supports.last
        rows.append((p,*counts,len(expected[p]),work['tests'],work['misses'],work['pairs']))
        print('reserve',p,counts[0],counts[-1],flush=True)
    table(out/'d10-modes-reserve-work.tsv',
          'parent t100 t105 t110 t125 t150 eligible comparisons misses pairs',rows)


def reserve(data, a21, out):
    pin(out/'after.tsv', AFTER)
    atlas = Atlas(Bank(data))
    parents = ledger(data/PREVIOUS, 9)
    anchors = sorted(parents, key=lambda k: (-parents[k][2], k))[:96]
    signed = {key(r): parse_terms(r['witness']) for r in records(a21/'proof/parents.tsv')}
    selected = defaultdict(lambda:defaultdict(set))
    for r in records(out/'after.tsv'):
        if r['rank'] != '0':
            ids = tuple(int(r['event'+str(i)]) for i in (1,2,3))
            selected[int(r['parent'])][ids].add(r['method'])
    old = {(int(r['parent']), int(r['i']), int(r['j']), int(r['k'])) for r in records(out/'features.tsv')}
    work, detail = [], []
    support = Supports(atlas)
    for p, bank in selected.items():
        parent = anchors[p-1]
        origin = Origin(support, Conditions(atlas.b,*parents[parent][:2]), signed[parent])
        for ids, methods in sorted(bank.items()):
            status = origin.classify(ids)
            check((status=='in_bank') == ((p,*ids) in old), 'reserve mismatch')
            total = sum(origin.gaps[i] for i in ids)
            detail.append((p,*ids,total,status,int('direct' in methods),int('modes' in methods)))
    table(out/'reserve.tsv','parent i j k prior_gap status direct modes',detail)
    for method in (*POLICIES,'union'):
        rows = [r for r in detail if method=='union' or r[6+POLICIES.index(method)]]
        for threshold in THRESHOLDS:
            eligible = [r for r in rows if r[5] in ('in_bank','reprice') and r[4] < round(UNIT*threshold)]
            work.append((method,threshold,len(rows),len(eligible),len({r[0] for r in eligible}),
                         sum(r[5] not in ('in_bank','reprice') for r in rows)))
    table(out/'d10-modes-reserve.tsv','method ceiling seats cover parents no_hub',work)


def paid(a21, out):
    catalog = {}
    for r in records(out/'reserve.tsv'):
        for method in POLICIES:
            if int(r[method]):
                ids = tuple(int(r[k]) for k in ('i','j','k'))
                catalog[int(r['parent']),method,ids] = (int(r['prior_gap']),r['status'])
    summary = defaultdict(Counter)
    details = []
    for r in records(a21/'forecast/after-grade.tsv'):
        p, method = int(r['parent']), r['method']
        if r['strict'] != '1':
            check(r['paid']=='-', 'unverified purchase')
            continue
        prices = [tuple(map(int, x.split(','))) for x in r['paid'].split(';')]
        check(prices and len(prices)==len(set(prices)), 'bad price')
        values = [catalog[p,method,ids] for ids in prices]
        maxgap = max(v for v, _ in values)
        origin = Counter(s for _,s in values)
        stale = len(values)-origin['in_bank']
        unknown = stale-origin['reprice']
        for arm in (method, method+'-new') if r['prior']=='0' else (method,):
            summary[arm].update(closures=1, paid=len(prices), present=origin['in_bank'], reprice=origin['reprice'],
                                other=unknown, covered=int(not stale), licensed=int(not unknown),
                                under2=int(not unknown and maxgap < 2*UNIT))
        details.append((p,method,r['prior'],len(prices),origin['in_bank'],origin['reprice'],unknown,maxgap))
    table(out/'paid.tsv','parent method old paid present reprice other max_gap',details)
    fields = 'closures paid present reprice other covered licensed under2'
    table(out/'d10-modes-paid.tsv','arm '+fields,
          [[arm,*(summary[arm][k] for k in fields.split())] for arm in ('direct','modes','direct-new','modes-new')])


if __name__ == '__main__':
    data, a21, out = map(Path,sys.argv[2:])
    if sys.argv[1] == 'reserve':
        reserve(data,a21,out)
    elif sys.argv[1] == 'cost':
        cost(data,a21,out)
    elif sys.argv[1] == 'paid':
        paid(a21,out)
    else:
        raise ValueError('reserve|cost|paid')
