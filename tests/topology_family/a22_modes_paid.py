"""Which signed-domain forecasts transfer? Did a satisfied row matter?

Requires authenticated price replays of the controls and both decision
panels. No fitting. Each necessity claim has a complete opposite point
or an exact common convex mixture on the same signed address.
"""
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a21_forecast_oracle import decode
from a21_modes_grade import sign
from a22_modes import location
from a22_modes_grade import read_orders, save
from a22_modes_paired import DRAWS, REFRESH, plan
from a22_forecast_grade import ARMS, PROBES, offers
from a22_forecast_reuse import join

CATALOG = 'larch3-A19-B19.eMcgLgLA/repacking/catalog.tsv'
POLICIES = (*ARMS,*PROBES,'union',*REFRESH,*DRAWS,'paired-union')


def bank(path):
    counts = defaultdict(dict)
    for r in records(path):
        p = int(r['parent'])
        ids = tuple(int(r[x]) for x in ('i','j','k'))
        check(ids not in counts[p], 'repeated row')
        counts[p][ids] = int(r['deficit']) if 'deficit' in r and 'hub' not in r else 1
    return counts


def transfer(out, labels, old, matched, later):
    rows = []
    bins = Counter()
    for p,k in labels.items():
        a,b,c = set(old[p]),set(matched[p]),set(later[p])
        groups = [a&b&c,(a-b)&c,(b-a)&c,c-(a|b)]
        check(sum(map(len,groups))==len(c),'lost child row')
        sums = [sum(later[p][ids] for ids in group) for group in groups]
        rows.append((p,*k,len(a),len(b),len(c),len(a&b),*map(len,groups),*sums))
        bins[1,1,0] += len((a&b)-c)
        bins[1,0,0] += len(a-b-c)
        bins[0,1,0] += len(b-a-c)
        for key,group in zip(((1,1,1),(1,0,1),(0,1,1),(0,0,1)),groups,strict=True):
            bins[key] += len(group)
    table(out/'d10-modes-transfer.tsv','parent box piece path base pair child overlap same base_only pair_only '
          'neither same_weight base_only_weight pair_only_weight neither_weight',rows)
    table(out/'d10-modes-transitions.tsv','base pair child triples',
          [(*key,bins[key]) for key in sorted(bins)])


def witnesses(paths, labels):
    points = defaultdict(dict)
    for level,path in paths:
        for r in records(path):
            p = int(r['parent'])
            if r['strict']=='0' and p in labels:
                check(location(r)==labels[p],'foreign signed point')
                points[p].setdefault(r['witness'],level+'/'+r['stage'])
    return points


def catalog(data):
    path = data/CATALOG
    pin(path,'b39befec1a22a6eb51c576289c6a7bf9b13544fe94794331bb8f6dd86ed3203d')
    return {int(r['row']):(parse_terms(r['body']),int(r['rhs'])) for r in records(path)}


def deficits(rows, certified, universe):
    output = {}
    events = {j for q in universe for j in q}
    for text, key in certified.items():
        point = parse_terms(text)
        slack = {}
        for j in events:
            body,b = rows[j] if j>=0 else ({-j:1},0)
            slack[j] = sum(point.get(i,0)*c for i,c in body.items())-UNIT*b
        check(min(slack.values(),default=0)>=0,'invalid slack')
        output[key] = {q:UNIT-sum(slack[j] for j in q) for q in universe}
    return output


def necessary(points, menu, q):
    """Can a known price point survive all but this one row?"""
    other = menu-{q}
    for left,a in points.items():
        if all(a[t]<=0 for t in other):
            check(a[q]>0,'certified strict versus feasible point')
            return left,'-',0,1,a[q]
    for (left,a),(right,b) in combinations(points.items(),2):
        t = join(a,b,other)
        if t is None:
            continue
        r,s = t.numerator,t.denominator
        check(0<r<s and all((s-r)*a[u]+r*b[u]<=0 for u in other),'inadmissible mixture')
        diff = (s-r)*a[q]+r*b[q]
        check(diff>0,'certified strict versus feasible mixture')
        return left,right,r,s,diff
    return None


def summarize(out, labels, masses, report):
    summary, contrasts = [], []
    for m in POLICIES:
        totals = Counter()
        changed, boxes = [],Counter()
        for p,k in labels.items():
            value = report[p,m]
            totals.update(value)
            d = value['strict']-report[p,'child-direct']['strict']
            changed.append(d)
            boxes[k[0]] += d
        fraction = sum(masses[p]*report[p,m]['strict'] for p in labels)/sum(masses.values())
        summary.append([m,len(labels),*(totals[k] for k in FIELDS.split()),f'{fraction:.10g}'])
        contrasts.append([m,*sign(changed),*sign(boxes.values())])
    table(out/'d10-modes-priced.tsv','method parents '+FIELDS+' closed_fraction',summary)
    table(out/'d10-modes-paired-signs.tsv','method won lost tied p boxes_won boxes_lost boxes_tied box_p',contrasts)


FIELDS = ('offers hits strict paid old matched satisfied necessary necessary_satisfied '
          'closures_needing_satisfied paid_outside_child_direct')


def run(data,root,out):
    base = root/'forecast'
    labels = {int(r['parent']):location(r) for r in records(base/'control.tsv') if r['strict']=='0'}
    previous, actual, alternate, draws = (read_orders(out/f'{k}.tsv') for k in
                                            ('lock','after','matched-order','draws'))
    old,matched,later = (bank(out/f'{k}.tsv') for k in ('features','matched-bank','child-bank'))
    transfer(out,labels,old,matched,later)
    wave = ledger(root/'proof',12)
    masses = {p:wave[k][2] for p,k in labels.items()}
    audits = {(int(r['parent']),r['method']):r for path in (base/'cases.tsv',out/'paired-cases.tsv')
              for r in records(path)}
    points = witnesses((('base',base/'control-prices.tsv'),('main',base/'menu-prices.tsv'),
                        ('paired',out/'paired-prices.tsv')),labels)
    before = {k:tuple(v) for k,v in previous.items()}
    after = {k:tuple(v) for k,v in actual.items()}
    rows = catalog(data)
    detail, per_menu, report = [],[],{}
    for p,k in labels.items():
        choices = offers(p,before,after) | plan(p,alternate,actual,draws)
        check(set(choices)==set(POLICIES),'method mismatch')
        universe = set().union(*choices.values())
        prices = deficits(rows,points[p],universe)
        point = prices['base/pairs']
        check({q for q in universe if point[q]>0} == (later[p].keys() & universe),'wrong child bank')
        for src in (old[p],matched[p]):
            # An ancestor disjoint-support witness with positive deficit
            # remains licensed at a descendant satisfying all pair rows.
            check(all(point[t]<=0 or t in later[p] for t in src.keys() & universe),'missing inherited hit')
        for m in POLICIES:
            menu = frozenset(choices[m])
            result = audits[p,m]
            charged = set(decode(result['paid']))
            win = int(result['strict'])
            hits = len(later[p].keys() & menu)
            check(location(result)==k and int(result['offered'])==len(menu) and charged<=menu and
                  hits==int(result.get('violated',result.get('violations'))) and
                  win==int(bool(charged)),'receipt scope')
            needed = set()
            for q in sorted(charged):
                proof = necessary(prices,menu,q)
                if proof:
                    needed.add(q)
                    detail.append((p,m,*q,point[q],int(q in previous[p,'direct']),
                                   int(q in actual[p,'direct']),*proof))
            counts = dict(offers=len(menu),hits=hits,strict=win,paid=len(charged),
                          old=len(charged & old[p].keys()),matched=len(charged & matched[p].keys()),
                          satisfied=len(charged-later[p].keys()),necessary=len(needed),
                          necessary_satisfied=len(needed-later[p].keys()),
                          closures_needing_satisfied=int(bool(needed-later[p].keys())),
                          paid_outside_child_direct=len(charged-set(actual[p,'direct'])))
            report[p,m] = counts
            per_menu.append([p,m,*counts.values()])
    summarize(out,labels,masses,report)
    table(out/'menu-data.tsv','parent method '+FIELDS,per_menu)
    table(out/'sensitive.tsv','parent method i j k child_deficit parent_top child_top left right num den deficit_num',detail)
    table(out/'d10-modes-sensitive.tsv','parent method i j k child_deficit parent_top child_top left right num den deficit_num',
          detail)
    root_files = ['forecast/control.tsv','forecast/control-prices.tsv','forecast/cases.tsv','forecast/menu-prices.tsv']
    files = [f'd10-modes-{x}.tsv' for x in ('transfer','transitions','priced','paired-signs','sensitive')]
    save(out,root,'readout',['paired.sha256','sensitive.tsv','menu-data.tsv',*files],root_files)


if __name__ == '__main__':
    run(*map(Path,sys.argv[1:]))
