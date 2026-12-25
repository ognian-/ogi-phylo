"""Allow a terminal in the short first pass and license its open box at the next wave."""
from collections import Counter
from time import process_time_ns

from a19_repack import check, masks
from a19_repack_rows import terms, parse_terms
from a28_cut_branch import Memory, stream
from a28_cut_support import Support, CUT
from a28_reprice import Results
from a31_frontier import model, SEED, POINT
from a32_join import Join, JOIN, PROBE
from a32_frontier import recheck, BANK, CASES
from a33_grow import Growth, GROW, WORK
from a34_display import Floors, WITNESS, translate, checked
from a36_words import Study
from u29_exchange import A28
from u30_frontier import QUARTET, RESULT, physical, physical_nonzero, separate
from u30_population import partition

OFFER = 'rank wave physical displays rows added'
TIME = 'rank wave phase cpu_ns'
COLUMNS = dict(visits=RESULT,support=CUT,quartets='rank wave '+QUARTET,cases=CASES,
               offers=OFFER,bank=BANK,probes=PROBE,joined=JOIN,work=WORK,grown=GROW,displays=WITNESS)
BUDGET = 383
WAVES = 7


def order(cap):
    return sorted((n for n in cap if cap[n]),key=lambda n:(-cap[n],n))


def run(root,data,states,previous,mode):
    fit = mode=='fit'
    s = model(data)
    study = Study(root,data,s.b,mode)
    earlier = study.earlier()
    prior = Memory(data/A28/'cuts/first/memory.tsv',None)
    grow = join = None
    prices = stream(root/'prices.tsv',SEED,fit)
    points = stream(root/'points.tsv',POINT,fit)
    logs = {name:Results(root/(name+'.tsv'),fields,not fit) for name,fields in COLUMNS.items()}
    if fit:
        times = Results(root/'times.tsv',TIME,False)

    def pay(phase):
        cost = process_time_ns()-cpu
        if fit:
            times.add((n,wave,phase,cost))
        return cost

    def install(row,source):
        if row in state.bank:
            return False
        state.bank.append(row)
        name = 'new_display' if source=='display' else source
        state.labels.append(name)
        if source=='display':
            value = checked(p,index,s.c.need,row,g.model,s.b)
        else:
            value = translate(p,index,s.c.need,row)
        p.rows.append(value)
        logs['bank'].add((n,wave,name,terms(dict(row[0])),row[1]))
        return True

    after = previous.copy()
    for n in order(previous):
        wave = 0
        cpu = process_time_ns()
        state = states[n]
        s.setup(n)
        p,stack,need,ban,bank = state.model
        cover = state.cover
        check(need==s.c.need and ban==s.c.ban and bank is s.b and state.pending
              and [b for b,_ in stack]==state.pending and
              (cover.terminal is not None)==bool(int(state.last['point'])),'foreign parent')
        index = {i:j for j,i in enumerate(s.b.copies)}
        for cut in earlier:
            install(cut,'prior_colour')
        pay('setup')
        used = 0
        # A seed terminal already has a paid proposal. Recheck it under
        # the new inequalities before spending another LP price.
        for wave in range(2,2+WAVES):
            if cover.terminal is not None:
                x = physical(s,cover.terminal)
                pos = [m for m,j in p.bits.items() if cover.terminal.get(j,0)]
                start = len(state.bank)
                extra = study.request('live',n,wave,physical_nonzero(s,cover.terminal))
                cpu = process_time_ns()
                for cut in extra:
                    install(cut,'colour')
                if grow is None:
                    grow = Growth(s.b,study.grow.list)
                work,grown = grow.test(x,n,wave)
                logs['work'].add(work)
                for j in grown:
                    logs['grown'].add(j)
                    install((tuple(parse_terms(j[4]).items()),j[7]),'grow')
                cost = pay('grow')
                print('grow',*work,'cpu',round(cost/1e9,2),flush=True)
                cpu = process_time_ns()
                if join is None:
                    join = Join(s.b)
                probe,joined = join.prove(s.c,x,n,wave)
                logs['probes'].add(probe)
                for j in joined:
                    logs['joined'].add(j)
                    install((tuple(parse_terms(j[-2]).items()),j[-1]),'join')
                pay('join')
                cpu = process_time_ns()
                g = Support(s)
                floors = Floors(n,p,s,g.model,index)
                support,steps,details = [],[],[]
                args = g,s,cover.terminal,Counter(),n,wave,support,steps,details
                fresh = separate(*args) if fit else recheck(root,*args)
                for label,lines in (('support',support),('quartets',steps),('cases',details)):
                    for line in lines:
                        logs[label].add(line)
                for row in fresh:
                    install(row,'support' if support else 'quartet')
                display = floors.add(wave,floors.current(cover.terminal,x),install,logs['displays'])
                count = len(fresh)+len(joined)+len(grown)+display+len(extra)
                logs['offers'].add((n,wave,terms(physical_nonzero(s,cover.terminal)),masks(pos),
                                    count,len(state.bank)-start))
                pay('separate')
                if cover.valid(p,cover.terminal):
                    check(len(state.bank)==start,'surviving cuts')
                    break
            cpu = process_time_ns()
            raw = cover.visit(s,p,prior,n,wave,'carry',len(state.bank),fit,prices,points,BUDGET-used)
            elapsed = pay('search')
            logs['visits'].add(raw)
            current = dict(zip(RESULT.split(),map(str,raw),strict=True))
            used += int(current['spent'])
            partition(current,state.last)
            state.last = current
            state.pending = [b for b,_ in stack]
            print(*raw,'used',used,'cpu',round(elapsed/1e9,2),flush=True)
            if not stack or used==BUDGET:
                break
        if not stack:
            after[n] = 0
        check(used<=BUDGET and (stack or not after[n]),
              "unfunded integer continuation")
    if fit:
        times.finish()
    else:
        check(next(prices,None) is None and next(points,None) is None,'unread prices')
    for log in logs.values():
        log.finish()
    study.finish()
    return after
