"""Reprice menus after deleting every currently satisfied triple.

All affected menus come from verified strict certificates with at least
one positively charged but initially nonviolated row. Strict receipts
using only violations survive the deletion with no work. Removing rows
preserves the feasible witness of every previously feasible menu.
"""
from collections import defaultdict
from pathlib import Path
import os
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_forecast_grade import offers
from a22_forecast_reuse import Library
from a22_modes import location
from a22_modes_grade import read_orders, save
from a22_modes_paired import plan


def run(data,root,out):
    base = root/'forecast'
    wave = ledger(root/'proof',12)
    initial = {int(r['parent']):r for r in records(base/'control-prices.tsv')}
    before, after, matched, draws = (read_orders(out/f'{k}.tsv') for k in ('lock','after','matched-order','draws'))
    old = {k:tuple(v) for k,v in before.items()}
    new = {k:tuple(v) for k,v in after.items()}
    menus = defaultdict(dict)
    for r in records(out/'menu-data.tsv'):
        if int(r['satisfied']):
            check(r['strict']=='1','non-strict positive price')
            menus[int(r['parent'])][r['method']] = int(r['satisfied'])
    existing = defaultdict(list)
    for family,path in (('base',base/'menu-prices.tsv'),('extra',out/'paired-prices.tsv')):
        for r in records(path):
            if int(r['parent']) in menus:
                existing[int(r['parent'])].append((family+'/'+r['stage'],r))
    fit = os.environ.get('A22_REFIT')=='1'
    if not fit:
        source = out/'drop-prices.tsv'
        if not source.exists():
            source = data/'larch3-A22-B22.UlN4aieW/modes/drop-prices.tsv'
        pin(source,'f1abbe185624379bb2358a61b13b7c31791588f56e078d63e581520bb7efa4c4')
        stored = records(source,FIELDS.split())
    problem = Atlas(Bank(data))
    details, prices = [],[]
    for p,methods in menus.items():
        control = initial[p]
        k = location(control)
        domain = Domain(problem,wave[k])
        domain.pair_rows = decode(control['clauses'])
        points = domain.gaps(parse_terms(control['witness']))
        source = offers(p,old,new) | plan(p,matched,after,draws)
        all_offers = {q for m in methods for q in source[m]}
        live = {q for q in all_offers if domain.classify(q)=='shared'}
        hitting = {q for q in live if sum(points[i] for i in q)<UNIT}
        lib = Library(domain,live)
        lib.add('pairs',control)
        for name,r in existing[p]:
            check(location(r)==k,'wrong signed point')
            lib.add(name,r)
        def resolve(m,ids):
            menu = frozenset(ids)
            reply = lib.find(menu)
            if reply is None:
                head = (p,*k,m)
                trial = domain.solve(head,menu) if fit else next(stored)
                domain.verify(head,menu,trial)
                prices.append(tuple(trial.values()))
                lib.add(m,trial)
                reply = lib.find(menu)
            check(reply is not None,'unresolved deletion')
            proof = lib.certify(menu,reply)
            kind,left,right,ratio = reply
            return [int(proof[0]),kind,left,right,ratio.numerator,ratio.denominator,encode(sorted(proof[1]))]
        for m,cost in methods.items():
            purchase = set(source[m]) & live
            keep = purchase & hitting
            result = resolve('drop/'+m,keep)
            details.append((p,m,len(purchase),len(keep),cost,*result))
        print('drop',p,'models',len(prices),flush=True)
    if not fit:
        check(next(stored,None) is None,'unconsumed deletion price')
    table(out/'drop-prices.tsv',FIELDS,prices)
    table(out/'d10-modes-drop.tsv','parent method shared kept charged_satisfied strict rule left right num den paid',
          details)
    save(out,root,'drop',['readout.sha256','drop-prices.tsv','d10-modes-drop.tsv'],
         ['forecast/control-prices.tsv','forecast/menu-prices.tsv'])


if __name__ == '__main__':
    run(*map(Path,sys.argv[1:]))
