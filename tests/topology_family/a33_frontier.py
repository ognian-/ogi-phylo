"""Reopen the paid A32 stacks and compare two kinds of projection at each terminal."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from time import process_time_ns, monotonic_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a27_events import coupling
from a27_soft import strengthen
from a28_cut_branch import Memory, stream
from a28_cut_support import Support, CUT
from a28_reprice import Results, key
from a28_tight import verify_rows
from a31_frontier import model, SEED, POINT, TIMES
from a32_join import A31, Join, JOIN, PROBE
from a32_frontier import append, restore, recheck, BANK, CASES, OFFER, INITIAL, BUDGET as OLD
from a32_terminal import receipt, verify
from a33_data import MAIN, EXTRA, SOURCE, A32, incoming, transferred, SIX
from a33_grow import Growth, GROW, WORK
from u29_exchange import A28
from u30_frontier import Cover, QUARTET, RESULT, physical, physical_nonzero, separate
from u30_population import partition

RANKS = {'main':MAIN,'next':EXTRA}
BUDGET = {374:(1535,383,16), 499:(1023,383,12), 952:(1023,383,12),
          353:(767,383,12), 1205:(767,383,12), **{n:(191,127,6) for n in EXTRA}}


def resume(src,s,p,prior,n,index,bank,cover,prev,budget):
    total,grant,_ = budget
    def source(name,columns):
        return (r for r in records(src/(name+'.tsv'),columns.split()) if int(r['rank'])==n)
    trail = source('prices',SEED)
    points = source('points',POINT)
    rows = list(source('bank',BANK))
    spent = 0
    for r in source('visits',RESULT):
        wave = int(r['wave'])
        for q in rows:
            if int(q['wave'])<=wave:
                append(p,index,bank,(tuple(parse_terms(q['body']).items()),int(q['rhs'])))
        actual = cover.visit(s,p,prior,n,wave,r['arm'],len(bank),False,trail,points,min(grant,total-spent))
        check(tuple(map(str,actual))==tuple(r.values()),'wrong carried price')
        partition(r,prev)
        prev = r
        spent += int(r['spent'])
    check(cover.stack and prev and next(trail,None) is None and next(points,None) is None,
          'missing carried cover')
    return prev,spent


def history(data,s,g,p,prior,n,index,bank,cover):
    if n not in SOURCE:
        return None,0
    prev,old = restore(data/A31,s,g,p,prior,n,index,bank,cover)
    for folder in SOURCE[n]:
        prev,spent = resume(data/A32/folder,s,p,prior,n,index,bank,cover,prev,OLD[folder])
        old += spent
    return prev,old


def run(root, data, fit, stage='main'):
    out = root/stage
    out.mkdir(exist_ok=not fit)
    limits,_ = incoming(data)
    parent = {int(r['rank']):key(r) for r in limits}
    s = model(data)
    prior = Memory(data/A28/'cuts/first/memory.tsv',None)
    paid = transferred(data)
    initial = receipt(s,data/A32)
    verify(s.b,initial)
    join = Join(s.b)
    grow = Growth(s.b,join.list)
    prices = stream(out/'prices.tsv',SEED,fit)
    points = stream(out/'points.tsv',POINT,fit)
    columns = dict(visits=RESULT, support=CUT, quartets='rank wave '+QUARTET, cases=CASES,
                   initial=INITIAL, offers=OFFER, bank=BANK, probes=PROBE, joined=JOIN,
                   work=WORK, grown=GROW)
    logs = {name:Results(out/(name+'.tsv'),fields,not fit) for name,fields in columns.items()}
    if fit:
        times = Results(out/'times.tsv',TIMES,False)

    def pay(phase):
        cost = process_time_ns()-cpu
        if fit:
            times.add((n,wave,phase,cost,monotonic_ns()-wall))
        return cost

    def install(row,source):
        if append(p,index,bank,row):
            logs['bank'].add((n,wave,source,terms(dict(row[0])),row[1]))

    for n in RANKS[stage]:
        total,grant,last = BUDGET[n]
        wave = 0
        cpu,wall = process_time_ns(),monotonic_ns()
        s.setup(n)
        check(parent[n]==s.k, 'foreign parent')
        g = Support(s)
        p,events = verify_rows(s)
        if not fit:
            other,count = coupling(s)
            check(count==events and other.bounds==p.bounds and other.bits==p.bits and
                  other.rows==p.rows, 'different event coupling')
        strengthen(p,g.model,s.b,s.c.need)
        index = {i:j for j,i in enumerate(s.b.copies)}
        bank = []
        cover = Cover(p)
        prev,old = history(data,s,g,p,prior,n,index,bank,cover)
        inherited = len(bank)
        for row in bank:
            logs['bank'].add((n,0,'inherited',terms(dict(row[0])),row[1]))
        for source,row in paid[n]:
            install(row,source)
        if n==374:
            check(SIX in bank and initial==physical(s,cover.terminal) and
                  not cover.valid(p,cover.terminal),'failed to retire old allocation')
        logs['initial'].add((n,*s.k,old,cover.closed,len(cover.stack),
                             int(cover.terminal is not None),inherited,len(bank)-inherited))
        pay('setup')
        used = 0
        for wave in range(1,last+1):
            if cover.terminal is not None:
                cpu,wall = process_time_ns(),monotonic_ns()
                x = physical(s,cover.terminal)
                start = len(bank)
                work,expanded = grow.test(x,n,wave)
                logs['work'].add(work)
                for j in expanded:
                    logs['grown'].add(j)
                    install((tuple(parse_terms(j[4]).items()),j[7]),'grow')
                cost = pay('grow')
                print('grow',*work,'cpu',round(cost/1e9,2),flush=True)
                cpu,wall = process_time_ns(),monotonic_ns()
                probe,joined = join.prove(s.c,x,n,wave)
                logs['probes'].add(probe)
                for j in joined:
                    logs['joined'].add(j)
                    install((tuple(parse_terms(j[-2]).items()),j[-1]),'join')
                pay('join')
                cpu,wall = process_time_ns(),monotonic_ns()
                support,steps,details = [],[],[]
                args = g,s,cover.terminal,Counter(),n,wave,support,steps,details
                fresh = separate(*args) if fit else recheck(out,*args)
                for label,lines in (('support',support),('quartets',steps),('cases',details)):
                    for line in lines:
                        logs[label].add(line)
                for row in fresh:
                    install(row,'support' if support else 'quartet')
                logs['offers'].add((n,wave,terms(physical_nonzero(s,cover.terminal)),
                                    len(fresh)+len(joined)+len(expanded),len(bank)-start))
                pay('separate')
                if cover.valid(p,cover.terminal):
                    check(len(bank)==start,'surviving cuts')
                    break
            cpu,wall = process_time_ns(),monotonic_ns()
            arm = 'seed' if prev is None else 'carry'
            result = cover.visit(s,p,prior,n,wave,arm,len(bank),fit,prices,points,min(grant,total-used))
            elapsed = pay('search')
            logs['visits'].add(result)
            current = dict(zip(RESULT.split(),map(str,result),strict=True))
            used += int(current['spent'])
            partition(current,prev)
            prev = current
            print(*result,'used',used,'cpu',round(elapsed/1e9,2),flush=True)
            if not cover.stack or used==total:
                break
    if fit:
        times.finish()
    else:
        check(next(prices,None) is None and next(points,None) is None,'unread prices')
    for log in logs.values():
        log.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('stage',choices=tuple(RANKS))
    cli.add_argument('--fit',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.fit,a.stage)
