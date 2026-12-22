"""Exploratory separation beyond the prospective parent opportunity bank.

Start with a verified child point satisfying the whole inherited bank.
Buy all newly violated disjoint-hub triples, retaining all prior offers.
Limit to six additional LP queries per region. Never discard an unclosed
address, including one where the generator runs out of suggestions.
"""
from argparse import ArgumentParser
from collections import defaultdict
from fractions import Fraction
from pathlib import Path

from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a21_modes import Supports
from a22_modes import location
from a22_modes_grade import save
from a23_modes_checks import validate
from a23_modes_grade import panels, rows

ROUNDS = 6


def seed(start,prices):
    points = {}
    for key in ('reference','right'):
        name = start[key]
        if name!='-':
            r = prices[name]
            check(r['strict']=='0' and r['witness']!='-','invalid starting point')
            points[key] = parse_terms(r['witness'])
    a = points['reference']
    if 'right' not in points:
        return a
    b = points['right']
    w = Fraction(int(start['num']),int(start['den']))
    check(0<w<1,'invalid convex mixture')
    return {i:(1-w)*a.get(i,0)+w*b.get(i,0) for i in a.keys()|b.keys()}


def load(out,path):
    scope = {}
    prices = defaultdict(dict)
    for r in records(out/(path+'-cases.tsv')):
        if r['method']=='bank':
            scope[location(r)] = r
    for r in records(out/(path+'-prices.tsv'),FIELDS.split()):
        prices[location(r)][r['stage']] = r
    return scope,prices


def acquire(data,run,out,fit):
    old,_,banks,menus = validate(data,run,out)
    wave = ledger(run/'proof',14)
    atlas = Atlas(Bank(data))
    search = Supports(atlas)
    traces,costs,excluded = [],[],[]
    if not fit:
        source = records(run/'modes/fresh-prices.tsv',FIELDS.split())
    main,other = load(out,'aux'),load(out,'aux-siblings')
    scope,prices = main[0]|other[0],main[1]|other[1]
    count = 0
    for label,n,k,control,first in panels(run,out,old,banks,menus):
        r = scope.pop(k)
        if r['strict']=='1':
            continue
        model = Domain(atlas,wave[k])
        model.pair_rows = decode(control['clauses'])
        known = dict(pairs=control,first=first,**prices.get(k,{}))
        point = seed(r,known)
        active = {q for q in banks[n] if model.classify(q)=='shared'}
        gap = model.gaps(point)
        check(len(active)==int(r['shared']) and all(sum(gap[i] for i in q)>=UNIT for q in banks[n]),
              'incomplete parent bank')
        initial = len(active)
        for t in range(1,ROUNDS+2):
            new = {q for _,_,_,batch,_,_ in search.build(model.cond,point) for _,_,q in batch}
            check(not active&new and all(model.classify(q)=='shared' for q in new),
                  'repeated or illegal new row')
            bill = search.last
            metrics = [bill[x] for x in ('live','tests','pairs','disjoint','orientations')]
            if not new or t==ROUNDS+1:
                status = 'capped' if new else 'fixed'
                traces.append((label,n,*k,t,initial,len(active),len(new),status,'-',*metrics,0,0))
                break
            active.update(new)
            head = (n,*k,'fresh'+str(t))
            row = model.solve(head,active) if fit else next(source)
            strict,proof = model.verify(head,active,row)
            costs.append(tuple(row.values()))
            status = 'strict' if strict else 'continue'
            receipt = encode(sorted(proof)) if strict else '-'
            traces.append((label,n,*k,t,initial,len(active),len(new),status,receipt,*metrics,
                           row['rounds'],row['pivots']))
            if strict:
                check(set(proof)&new,'no new debit in a new proof')
                excluded.append(k)
                break
            point = parse_terms(row['witness'])
        count += 1
        if count%4==0:
            print(label,count,'fit',len(costs),'new',len(excluded),'last',status,flush=True)
    check(not scope and (fit or next(source,None) is None),'additional fresh records')
    table(out/'fresh-prices.tsv',FIELDS,costs)
    table(out/'d10-modes-fresh.tsv','cohort parent box piece path iteration inherited active fresh status '
          'paid live tests pairs disjoint orientations rounds pivots',traces)
    table(out/'fresh-excluded.tsv','box piece path',sorted(excluded))
    save(out,run,'fresh',['fresh-prices.tsv','fresh-excluded.tsv','d10-modes-fresh.tsv',
                          'aux.sha256','aux-siblings.sha256'],['proof/leaves-14.tsv'])
    print(count,'survivors',len(costs),'models',len(excluded),'new exclusions')


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('data','run','out'):
        p.add_argument(name,type=Path)
    p.add_argument('--fit',action='store_true')
    acquire(**vars(p.parse_args()))
