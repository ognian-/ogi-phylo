"""Measure identical scalar and joint d10 price thresholds before and after signing."""
from argparse import ArgumentParser
from pathlib import Path
from time import process_time_ns, monotonic_ns

from a19_repack import check
from a19_repack_rows import terms
from a24_volume import Factors
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget, Overflow
from a29_condition import condition
from a29_data import Panel, RANKS
from a29_price import EXTENSION
from a29_tail import Meter, count

TICKET = 'rank scope path scale method'
SUMMARY = TICKET+' terms done status products scans slots peak tail'
RECEIPT = TICKET+' index sign marks forced bans products scans slots value'
TIMING = TICKET+' cpu_ns wall_ns'
READINGS = 'rank scale bank threshold loss fee'
RELAXED = (3000000,16000000,1000000)
SIGNED = (25000000,120000000,8000000)
ORDER = ((8,'third'),(8,'pair'),(4,'sum'),(4,'joint'),(8,'sum'),(8,'joint'))


def menu(p,n,writer):
    f = Factors(297,p.parents[n][0],frozenset())
    options = {}
    for scale in (4,8):
        prices = []
        for bank,cert in zip(('block','soft','third'),p.certs[n],strict=True):
            _,t,w,loss = scheme(f,cert,scale,Budget())
            writer.add((n,scale,bank,t,loss,terms(w)))
            prices.append((t,w))
        keys = set().union(*(w.keys() for t,w in prices))
        combined = sum(t for t,w in prices),{x:sum(w.get(x,0) for t,w in prices) for x in keys}
        options[scale,'sum'] = (combined,)
        options[scale,'joint'] = tuple(prices)
        options[scale,'third'] = (prices[2],)
        options[scale,'pair'] = tuple(prices[:2])
    return options


def tasks(p,n):
    for k,(m,_,poly) in p.children[n].items():
        yield (n,'audit',k[-1],0,'mass'),poly,m
    free = p.parents[n][0]
    for scale,method in ORDER:
        if n in EXTENSION and scale!=8:
            continue
        yield (n,'relaxed','-',scale,method),[(1,None,free,frozenset())],None
    for scale in ((8,) if n in EXTENSION else (8,4)):
        for method in ('sum','joint'):
            for k,(m,_,poly) in p.children[n].items():
                yield (n,'signed',k[-1],scale,method),poly,m


def measure(ticket,poly,maximum,prices,receipt):
    n,scope,path,scale,method = ticket
    limits = RELAXED if scope=='relaxed' else SIGNED
    if n in EXTENSION and '-' in method:
        limits = (5000000,24000000,2000000)
    bill = Meter(*limits)
    result,done = 0,0
    start,wall = process_time_ns(),monotonic_ns()
    status = 'ok'
    try:
        for i,(z,m,need,ban) in enumerate(poly,1):
            a,b,c = bill.products,bill.scans,bill.slots
            active = (need,ban,prices)
            if scope=='signed':
                active = condition(need,ban,prices,bill)
            if active is None:
                value = marks = forced = bans = 0
            else:
                required,blocked,vectors = active
                value = count(297,required,blocked,vectors,bill)
                marks = len(set().union(*(w.keys() for t,w in vectors)))
                forced,bans = len(required-need),len(blocked)
            if scope=='audit':
                check(value==m,'signed term mass disagreement')
            if m is not None:
                check(0<=value<=m,'tail exceeds term')
            receipt.add((*ticket,i,z,marks,forced,bans,bill.products-a,bill.scans-b,bill.slots-c,value))
            result += z*value
            done += 1
        check(result>=0 and (maximum is None or result<=maximum),'invalid recombined upper')
    except Overflow as refusal:
        check(scope!='audit','signed mass refused')
        status,result = str(refusal),'-'
    elapsed = process_time_ns()-start,monotonic_ns()-wall
    return ((*ticket,len(poly),done,status,bill.products,bill.scans,bill.slots,bill.peak,result),
            (*ticket,*elapsed))


def run(out,data,replay,ranks=RANKS):
    panel = Panel(out,data,ranks)
    cards = Results(out/'readings.tsv',READINGS,replay)
    receipt = Results(out/'terms.tsv',RECEIPT,replay)
    results = Results(out/'trials.tsv',SUMMARY,replay)
    if not replay:
        timings = Results(out/'times.tsv',TIMING,False)
    for n in ranks:
        options = menu(panel,n,cards)
        for ticket,poly,m in tasks(panel,n):
            prices = options.get(ticket[-2:],((0,{}),))
            trial,elapsed = measure(ticket,poly,m,prices,receipt)
            results.add(trial)
            if not replay:
                timings.add(elapsed)
            print(*ticket,trial[7],trial[8],f'{elapsed[-2]/1e9:.2f}s',flush=True)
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
