"""Recount refused signed groups on required-only outer regions at fixed cost."""
from argparse import ArgumentParser
from pathlib import Path
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import parse_terms
from a28_reprice import Results
from a28_tail import Overflow
from a29_condition import condition
from a29_data import Panel
from a29_groups import groups
from a29_local import LOCAL
from a29_measure import READINGS, RELAXED, SUMMARY
from a29_price import EXTENSION
from a29_tail import Meter, count

TICKET = 'rank path group method'
TRIAL = TICKET+' products scans slots status tail'
TIME = TICKET+' cpu_ns'


def run(out,data,replay):
    panel = Panel(out,data,EXTENSION)
    def price(r):
        return int(r['threshold']),parse_terms(r['fee'])
    parents = {(int(r['rank']),r['bank']):price(r)
               for r in records(out/'readings.tsv',READINGS.split())
               if r['scale']=='8' and r['bank'] in ('block','soft')}
    prices = iter(records(out/'group-readings.tsv',LOCAL.split()))
    prior = iter(records(out/'group-trials.tsv',SUMMARY.split()))
    results = Results(out/'fallback.tsv',TRIAL,replay)
    if not replay:
        timings = Results(out/'fallback-times.tsv',TIME,False)
    for n in EXTENSION:
        pair = tuple(parents[n,k] for k in ('block','soft'))
        for adr,_,_,_,_,need,_,_ in groups(panel,n):
            row = next(prices)
            check(tuple(row[k] for k in ('rank','path','group'))==tuple(map(str,adr)),
                  'foreign conditional price')
            third = price(row)
            for method,tests in (('third',(third,)),('joint',pair+(third,))):
                old = next(prior)
                check((old['rank'],old['path'],old['method'])==
                      (str(n),adr[1],method+'-'+str(adr[2])),'foreign group refusal')
                if old['status']=='ok':
                    continue
                # These licences are necessary on the group. Count all trees
                # extending its common requirements which meet the licence.
                # Any outside hit included by dropping bans is harmless.
                bill = Meter(*RELAXED)
                start = process_time_ns()
                status = 'ok'
                try:
                    active = condition(need,frozenset(),tests,bill)
                    value = 0 if active is None else count(297,*active,bill)
                except Overflow as refusal:
                    status,value = str(refusal),'-'
                cpu = process_time_ns()-start
                results.add((*adr,method,bill.products,bill.scans,bill.slots,status,value))
                if not replay:
                    timings.add((*adr,method,cpu))
                print(*adr,method,status,bill.products,f'{cpu/1e9:.2f}s',flush=True)
    check(next(prices,None) is None and next(prior,None) is None,'unapplied refusal')
    results.finish()
    if not replay:
        timings.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check)
