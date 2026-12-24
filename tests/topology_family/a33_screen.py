"""Restrict each positive piece with common prices and any survivors from A31."""
from collections import defaultdict, Counter
from time import process_time_ns

from a19_repack import check, parse, masks, records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a28_reprice import Results
from a29_price import inputs
from a29_signed import partition
from a30_data import ADDR
from a30_read import aligned
from a31_mass import count, separate
from a31_report import owner
from a31_screen import Screen, Piece, COLUMNS, SLOTS
from a32_join import A31
from a32_boxes import restrict
from a33_data import SOURCE

SCREEN = ADDR+' terms regions active live volume_slots products slots limited cap'
TIMES = ADDR+' cpu_ns'


def starts(data,p):
    pieces = defaultdict(dict)
    for r in records(data/A31/'pieces.tsv'):
        a = owner(r)
        if a[0] in SOURCE and p.initial[a]:
            pieces[a][int(r['cell'])] = None if r['status']=='empty' else parse(r['forced'])
    return pieces


def screen(root,data,p,posted,mode):
    prior = starts(data,p)
    old = inputs(data,p.ranks)
    group_prices = {owner(r):(int(r['floor']),parse_terms(r['fee']))
                    for r in records(root/'common-prices.tsv')}
    checking = mode in ('ledger','check')
    ledger = mode=='ledger'
    path,stamp = root/'pieces.tsv',root/'piece-times.tsv'
    charges = root/'d10-pieces.tsv'
    if ledger:
        cards = iter(records(path,COLUMNS.split()))
        stamps = iter(records(stamp,TIMES.split()))
        sheet = iter(records(charges,SCREEN.split()))
    else:
        sheet = Results(charges,SCREEN,checking)
        cards = Results(path,COLUMNS,checking)
        if not checking:
            stamps = Results(stamp,TIMES,False)
    initial,regions,totals = {},{},Counter()
    seen = defaultdict(list)
    for g in p.groups:
        start = process_time_ns()
        a = g.address
        n = a[0]
        pieces = partition(g.poly)[1]
        seen[a[:5]].extend((u,v|g.ban) for z,u,v in pieces)
        work = Counter()
        if ledger:
            r = next(sheet)
            aligned(r,ADDR+' terms regions',(*a,len(g.poly),g.pieces))
            work.update({k:int(r[c]) for k,c in (('slots','volume_slots'),('products','products'))})
            check(min(work.values())>=0,'invalid volume receipt')
        elif n not in SOURCE:
            check(count(g,work)==g.mass,'incorrect weighted input')
        active = regions[a] = []
        steps = earlier = limited = 0
        if posted[a]:
            if not ledger:
                pred = [group_prices[a]]
                for k,cert in old[n].values():
                    check(k==p.keys[n],'foreign ancestor')
                    pred.append(restrict(cert,g.need,g.ban))
                test = Screen(pred)
            if n in SOURCE:
                check(len(prior[a])==g.pieces,'changed A31 cover')
            for j,(sign,u,v) in enumerate(pieces,1):
                inherited = prior[a][j] if n in SOURCE else frozenset()
                if inherited is None:
                    continue
                earlier += 1
                u,v = u|inherited,v|g.ban
                check(sign==1 and not u&v,'invalid inherited cell')
                if ledger:
                    q = next(cards)
                    aligned(q,ADDR+' cell',(*a,j))
                    status,slots,more = q['status'],int(q['slots']),parse(q['forced'])
                else:
                    status,slots,more = test.restrict(u,v)
                check(status in ('empty','live','slots') and 0<=slots<=SLOTS and
                      not more&(u|v) and (not more or status=='live'),'incorrect sign screen')
                amount = 0
                if status!='empty':
                    u = u|more
                    amount = Factors(297,u,frozenset()).total
                    active.append(Piece(j,u,v,amount))
                if ledger:
                    check(int(q['volume'])==amount,'wrong charge')
                else:
                    cards.add((*a,j,status,slots,masks(more),amount))
                steps += slots
                limited += status=='slots'
        initial[a] = min(posted[a],sum(c.upper for c in active))
        q = (*a,len(g.poly),g.pieces,earlier,len(active),work['slots'],work['products'],
             steps,limited,initial[a])
        if ledger:
            aligned(r,SCREEN,q)
            t = next(stamps)
            aligned(t,ADDR,a)
            elapsed = int(t['cpu_ns'])
            check(elapsed>0,'unpaid signed screening')
            totals.update(cpu_ns=elapsed)
        else:
            sheet.add(q)
            if not checking:
                stamps.add((*a,process_time_ns()-start))
        totals.update(terms=len(g.poly),pieces=g.pieces,checked=earlier,live=len(active),
                      slots=steps,refused=limited)
    for cells in seen.values():
        separate(cells)
    if ledger:
        check(all(next(it,None) is None for it in (sheet,cards,stamps)),'unused screen')
    else:
        for output in (sheet,cards):
            output.finish()
        if not checking:
            stamps.finish()
    print('positive pieces',dict(totals),flush=True)
    return initial,regions,totals


if __name__=='__main__':
    from argparse import ArgumentParser
    from pathlib import Path
    from a33_price import run
    from a33_groups import panel
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('data',type=Path)
    parser.add_argument('mode',choices=('fit','check','ledger'))
    args = parser.parse_args()
    prior,_ = run(args.out,args.data,'ledger')
    screen(args.out,args.data,panel(args.data),prior,args.mode)
