"""Spend a final signed allowance on the largest remaining split terminals."""
from argparse import ArgumentParser
from pathlib import Path

from a19_repack import check, parse, records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a30_branch import NODE, DEPTH
from a30_measure import Queries, distinct
from a30_read import Reader, aligned

COUNT = 12
CAP = (750000,4000000,400000)


def plan(root):
    rows = list(records(root/'branches.tsv'))
    trials = list(records(root/'branch-trials.tsv'))
    prices = list(records(root/'branch-readings.tsv'))
    local = {(r['rank'],r['group'],r['bank']):r for r in records(root/'readings.tsv')}
    selected = []
    for r,t,p in zip(rows,trials,prices,strict=True):
        adr = tuple(r[k] for k in NODE.split())
        aligned(t,NODE,adr)
        aligned(p,NODE,adr)
        if len(r['route'])!=DEPTH or t['tail'] in ('-','0'):
            continue
        cards = tuple(local[r['rank'],r['group'],k] for k in ('block','soft'))+(p,)
        address = (int(r['rank']),int(r['box']),int(r['piece']),r['parent'],r['path'],
                   int(r['group']),int(r['leaf']),r['route'])
        selected.append((-int(t['tail']),address,parse(r['required']),parse(r['forbidden']),cards))
    return sorted(selected)[:COUNT]


def measure(root,replay):
    q = Queries(root,'terminal-',NODE,replay)
    for negative,adr,u,v,cards in plan(root):
        prices = []
        for r in cards:
            q.cards.add((*adr,r['bank'],r['scale'],r['threshold'],r['loss'],r['fee']))
            prices.append((int(r['threshold']),parse_terms(r['fee'])))
        q.issue(adr,'terminal','direct',[(1,None,u,v)],-negative,distinct(prices),CAP)
    q.finish()


def improve(root,parts,arms,prior):
    reader = Reader(root,'terminal-',NODE,with_fits=False)
    probes = {}
    bounds = {(k,''):v for k,(fit,rs,v) in parts.items()}
    for k,(fit,r) in arms.items():
        if r.value is not None:
            bounds[k[:-1],k[-1]] = r.value
    for r in records(root/'branches.tsv'):
        key = (int(r['rank']),int(r['box']),int(r['piece']),r['parent'],r['path'],
               int(r['group']),int(r['leaf']))
        if (key,r['route']) not in bounds:
            bounds[key,r['route']] = Factors(297,parse(r['required']),frozenset()).total

    def fold(x):
        for k,path in sorted(x,key=lambda t:-len(t[1])):
            if (k,path+'0') in x:
                x[k,path] = min(x[k,path],x[k,path+'0']+x[k,path+'1'])
        return {k:x[k,''] for k in parts}
    check(fold(bounds.copy())==prior,'wrong pre-terminal cap')
    for negative,adr,u,v,cards in plan(root):
        r = probes[adr] = reader.read(adr,'terminal','direct',[(1,None,u,v)],-negative,CAP)
        if r.value is not None:
            bounds[adr[:-1],adr[-1]] = r.value
    reader.finish()
    return probes,fold(bounds)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    measure(a.out,a.check)
