"""Last targeted reading on the three positive pieces of rank 1632's sixth group."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from time import process_time_ns

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a27_entropy import Price
from a27_events import coupling
from a27_modes_base import current
from a27_soft import Layers, strengthen
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget, Overflow
from a28_tight import install, verify_rows
from a29_condition import condition
from a29_data import Panel
from a29_groups import groups
from a29_measure import SIGNED
from a29_price import strengthen_pairs, audit_rows
from a29_signed import partition
from a29_tail import Meter, count

N,G = 1632,6
BID = 'rank group leaf required forbidden pairs gains pivots active floor fee weights'
TRIAL = 'rank group leaf method products scans slots status value'
CLOCK = 'rank group leaf method cpu_ns'
ARMS = ('mass','third','joint','parent','group')


def run(root,data,refit,replay):
    panel = Panel(root,data)
    _,_,_,_,expected,base,blocked,poly = next(g for g in groups(panel,N) if g[0][2]==G)
    branches = partition(poly)[1]
    check(len(branches)==3,'unexpected positive partition')
    k = panel.keys[N]
    with TemporaryDirectory() as temp:
        s = current(Path(temp),data)
    install(s.b)
    model = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    outer = s.panel[k]
    marks = set(Price(s.b,panel.parents[N]).bits)
    p = root/'leaf-prices.tsv'
    old = None if refit else iter(list(records(p,BID.split())))
    receipts = Results(p,BID,not refit)
    results = Results(root/'leaf-trials.tsv',TRIAL,replay)
    if not replay:
        timings = Results(root/'leaf-times.tsv',CLOCK,False)

    def price(need,cert):
        return scheme(Factors(297,need,frozenset()),cert,8,Budget())[1:3]
    primary = tuple(price(panel.parents[N][0],cert) for cert in panel.certs[N])
    prior = next(r for r in records(root/'group-prices.tsv')
                 if int(r['rank'])==N and int(r['group'])==G)
    group = price(base,(int(prior['floor']),parse_terms(prior['fee'])))
    total = 0
    for z,(sign,need,ban) in enumerate(branches,1):
        check(sign==1 and base<=need,'not a positive refinement')
        ban = ban|blocked
        check(not need&ban,'contradictory branch')
        s.panel[k] = ((need,ban,*outer[0][2:]),*outer[1:])
        s.setup(N)
        q,_ = (coupling if refit else verify_rows)(s)
        check(q.bits.keys()<=marks,'new display on a positive branch')
        strengthen(q,model,s.b,need)
        pairs,extra = strengthen_pairs(q,s.b,need,model)
        if refit:
            weights,pivots = q.propose()
        else:
            r = next(old)
            weights,pivots = parse_terms(r['weights']),int(r['pivots'])
        cert = q.prove(weights)
        count_rows = audit_rows(q,s.b,need,extra,weights)
        receipts.add((N,G,z,masks(need),masks(ban),pairs,len(extra),pivots,count_rows,
                      cert[0],terms(cert[1]),terms(weights)))
        third = price(need,cert)
        menu = (((0,{}),),(third,),(*primary[:2],third),primary,(*primary[:2],group))
        for method,prices in zip(ARMS,menu,strict=True):
            meter = Meter(*SIGNED)
            start = process_time_ns()
            status = 'ok'
            try:
                active = (need,ban,prices)
                if method!='mass':
                    active = condition(need,ban,prices,meter)
                v = 0 if active is None else count(297,*active,meter)
                if method=='mass':
                    total += v
                    mass = v
                check(0<=v<=mass,'invalid positive tail')
            except Overflow as refusal:
                check(method!='mass','unsigned mass refused')
                v,status = '-',str(refusal)
            cpu = process_time_ns()-start
            results.add((N,G,z,method,meter.products,meter.scans,meter.slots,status,v))
            if not replay:
                timings.add((N,G,z,method,cpu))
            print(N,G,z,method,status,meter.products,str(v)[:9],len(str(v)),flush=True)
    check(total==expected,'positive pieces have the wrong total')
    check(refit or next(old,None) is None,'unapplied leaf price')
    receipts.finish()
    results.finish()
    if not replay:
        timings.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    flags = cli.add_mutually_exclusive_group()
    flags.add_argument('--check',action='store_true')
    flags.add_argument('--fit',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.fit,a.check)
