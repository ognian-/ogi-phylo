"""Resume A28 and A33 partitions and apply joint display floors to live returns."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from time import process_time_ns, monotonic_ns

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a27_events import coupling
from a27_soft import strengthen
from a28_cut_branch import Memory, stream
from a28_cut_support import Support, CUT
from a28_reprice import Results, key
from a28_tight import verify_rows
from a31_frontier import model, SEED, POINT, TIMES
from a32_join import Join, JOIN, PROBE
from a32_frontier import recheck, BANK, CASES, INITIAL
from a33_frontier import resume, history as earlier, BUDGET as OLD
from a33_grow import charge
from a34_data import MAIN, EXTRA, RETURN, RESERVE, SOURCE, A33, incoming, transferred, SIX, FIVE, display_seed
from a34_display import Floors, TESTS, WITNESS, translate
from a33_grow import Growth, GROW, WORK
from u29_exchange import A28
from u30_frontier import Cover, QUARTET, RESULT, physical, physical_nonzero, separate
from u30_population import partition

RANKS = {'main':MAIN,'next':EXTRA,'returns':RETURN}
ALL = {**RANKS,'reserve':RESERVE}
BUDGET = {**{n:(63,63,1) for n in RESERVE},
          **{n:(191,95,6) for n in MAIN+EXTRA}, **{n:(127,63,5) for n in RETURN}}
OFFER = 'rank wave physical displays rows added'


def history(data,s,g,p,prior,n,index,bank,cover):
    if n==586:
        saved,prices = display_seed(data)
        trail = iter(prices)
        result = cover.visit(s,p,prior,n,0,'seed',0,False,trail,iter(()),255)
        check(tuple(map(str,result))==tuple(saved.last.values()) and next(trail,None) is None
              and [name for name,box in cover.stack]==saved.pending,'changed A28 prices')
        return saved.last,len(prices)
    if n not in SOURCE:
        return None,0
    prev,old = earlier(data,s,g,p,prior,n,index,bank,cover)
    prev,spent = resume(data/A33/SOURCE[n],s,p,prior,n,index,bank,cover,prev,OLD[n])
    return prev,old+spent


def transfers(root,data,stage):
    prior = transferred(data)
    if stage!='reserve':
        return prior
    from a34_projection import licensed
    growth = [(tuple(parse_terms(r['row']).items()),int(r['bound'])) for name in RANKS
              for r in records(root/name/'grown.tsv',GROW.split())]
    extra = [('learned',cut) for cut in growth]+[('colour',cut) for cut in licensed(root)]
    return {n:[*prior[n],*extra] for n in RESERVE}


def run(root, data, fit, stage='main'):
    out = root/stage
    out.mkdir(exist_ok=not fit)
    limits,_ = incoming(data)
    parent = {int(r['rank']):key(r) for r in limits}
    s = model(data)
    prior = Memory(data/A28/'cuts/first/memory.tsv',None)
    paid = transfers(root,data,stage)
    for body,h in (SIX,FIVE):
        check(charge(s.b,tuple(i for i,v in body))==h,'wrong unconditional transfer')
    join = Join(s.b)
    grow = Growth(s.b,join.list)
    prices = stream(out/'prices.tsv',SEED,fit)
    points = stream(out/'points.tsv',POINT,fit)
    columns = dict(visits=RESULT, support=CUT, quartets='rank wave '+QUARTET, cases=CASES,
                   initial=INITIAL, offers=OFFER, bank=BANK, probes=PROBE, joined=JOIN,
                   work=WORK, grown=GROW, tests=TESTS, displays=WITNESS)
    logs = {name:Results(out/(name+'.tsv'),fields,not fit) for name,fields in columns.items()}
    if fit:
        times = Results(out/'times.tsv',TIMES,False)

    def pay(phase):
        cost = process_time_ns()-cpu
        if fit:
            times.add((n,wave,phase,cost,monotonic_ns()-wall))
        return cost

    def install(row,source):
        if row in bank:
            return False
        bank.append(row)
        p.rows.append(translate(p,index,s.c.need,row))
        logs['bank'].add((n,wave,source,terms(dict(row[0])),row[1]))
        return True

    for n in ALL[stage]:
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
        floors = Floors(n,p,s,g.model,index)
        floors.add(0,floors.transfer(data,logs['tests']),install,logs['displays'])
        check(FIVE in bank and SIX in bank,'missing charged projection')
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
                if n==952 and wave==1:
                    expected = [(tuple(parse_terms(r['body']).items()),int(r['rhs']))
                                for r in records(data/A33/'d10-terminal.tsv')]
                    check(len(expected)==3 and fresh==expected and len(steps)==3,
                          'lost carried quartet witnesses')
                display = floors.add(wave,floors.current(cover.terminal,x),install,logs['displays'])
                pos = [m for m,j in p.bits.items() if cover.terminal.get(j,0)]
                logs['offers'].add((n,wave,terms(physical_nonzero(s,cover.terminal)),masks(pos),
                                    len(fresh)+len(joined)+len(expanded)+display,len(bank)-start))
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
    cli.add_argument('stage',choices=tuple(ALL))
    cli.add_argument('--fit',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.fit,a.stage)
