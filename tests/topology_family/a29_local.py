"""Measure the grouped third price on the same display choices as before."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget
from a29_data import Panel, RANKS
from a29_price import EXTENSION
from a29_groups import BID, groups
from a29_measure import SUMMARY, RECEIPT, TIMING, measure

LOCAL = 'rank path group threshold loss fee'


def run(out,data,replay,ranks=RANKS):
    panel = Panel(out,data,ranks)
    cards = Results(out/'group-readings.tsv',LOCAL,replay)
    receipt = Results(out/'group-terms.tsv',RECEIPT,replay)
    results = Results(out/'group-trials.tsv',SUMMARY,replay)
    if not replay:
        timings = Results(out/'group-times.tsv',TIMING,False)
    bids = iter(records(out/'group-prices.tsv',BID.split()))
    for n in ranks:
        outer = Factors(297,panel.parents[n][0],frozenset())
        pair = tuple(scheme(outer,v,8,Budget())[1:3] for v in panel.certs[n][:2])
        for adr,ids,visits,leaves,mass,need,ban,poly in groups(panel,n):
            row = next(bids)
            check(tuple(row[k] for k in ('rank','path','group'))==tuple(map(str,adr)),
                  'foreign conditional price')
            cert = int(row['floor']),parse_terms(row['fee'])
            f = Factors(297,need,frozenset())
            _,h,fee,loss = scheme(f,cert,8,Budget())
            cards.add((*adr,h,loss,terms(fee)))
            for method,prices in (('third',((h,fee),)),('joint',pair+((h,fee),))):
                ticket = n,'signed',adr[1],8,method+'-'+str(adr[2])
                trial,elapsed = measure(ticket,poly,mass,prices,receipt)
                results.add(trial)
                if not replay:
                    timings.add(elapsed)
                print(*adr,method,trial[7],trial[8],f'{elapsed[-2]/1e9:.2f}s',flush=True)
    check(next(bids,None) is None,'unapplied group price')
    for stream in (cards,receipt,results):
        stream.finish()
    if not replay:
        timings.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    cli.add_argument('--extension',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check,EXTENSION if a.extension else RANKS)
