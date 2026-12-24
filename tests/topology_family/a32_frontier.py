"""Reopen paid proof covers. Reconstruct the U31 prices before installing any new rows."""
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
from a32_join import A31, MAIN, EXTRA, incoming, transfer, Join, JOIN, PROBE
from u29_exchange import A28
from u29_hub import certificate
from u30_frontier import tight
from u30_frontier import Cover, QUARTET, RESULT, physical, physical_nonzero, separate
from u30_population import partition

BANK = 'rank wave source body rhs'
OFFER = 'rank wave physical rows added'
INITIAL = 'rank box piece path prices closed open point inherited transfers'
CASES = 'rank wave hub i j option need a b center quartet'
BUDGET = {'main':(2047,511,10),'next':(767,511,12),'more':(511,255,8),'carry':(511,255,6)}
RANKS = {'main':MAIN[:1],'next':MAIN[1:],'more':EXTRA,'carry':(374,583)}
PREVIOUS = {374:'main',583:'more'}
OLD = (*MAIN,499)


def append(p, index, bank, row):
    body,rhs = row
    if row not in bank:
        bank.append(row)
        p.rows.append((tuple((index[i], c) for i,c in body),rhs))
        return 1
    return 0


def restore(root, s, g, p, prior, rank, index, bank, cover):
    if rank not in OLD:
        return None,0
    src = root/'extension'

    def source(name,columns):
        return (r for r in records(src/(name+'.tsv'),columns.split()) if int(r['rank'])==rank)

    trail = source('prices',SEED)
    points = source('points',POINT)
    supports = list(source('support',CUT))
    check(not list(source('quartets','rank wave '+QUARTET)), 'unexpected old quartet')
    spent = 0
    parent = None
    for row in source('visits',RESULT):
        wave = int(row['wave'])
        for r in supports:
            if int(r['wave'])==wave:
                fresh = g.replay(r)
                check(cover.terminal is not None, 'unlicensed old row')
                append(p,index,bank,fresh)
        actual = cover.visit(s,p,prior,rank,wave,row['arm'],len(bank),False,trail,points,255)
        check(tuple(map(str,actual)) == tuple(row.values()),'wrong U31 cover')
        partition(row,parent)
        parent = row
        spent += int(row['spent'])
    check(cover.stack and parent and next(trail,None) is None and next(points,None) is None,
          'incomplete U31 replay')
    return parent,spent


def replay_first(root,s,p,prior,n,index,bank,cover,prev):
    """Continue an A32 cover whose receipts were already verified by its earlier stage."""
    stage = PREVIOUS[n]
    src = root/stage
    total,grant,_ = BUDGET[stage]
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
          'missing first cover')
    return prev,spent


def recheck(folder,g,s,vector,_pressure,n,wave,support,steps,details):
    """Check the earned rows directly, independently of the discovery order."""
    x = physical(s,vector)
    new = []
    def source(name):
        return (r for r in records(folder/(name+'.tsv')) if (int(r['rank']),int(r['wave']))==(n,wave))
    for r in source('support'):
        new.append(g.replay(r))
        support.append(tuple(r.values()))
    for r in source('quartets'):
        check(not support,'mixed returns')
        ids = tuple(map(int,r['tight'].split(',')))
        check(set(ids)<=set(tight(g,x)),'invalid quartet premise')
        log = []
        z = certificate(g,x,ids,*(int(r[k]) for k in ('hub','i','j')),log)
        check(z and tuple(map(str,z))==tuple(r[k] for k in QUARTET.split()),'incorrect quartet')
        steps.append((n,wave,*z))
        details.extend((n,wave,*q) for q in log)
        new.append((tuple(parse_terms(z[-2]).items()),z[-1]))
    check(all(sum(x[i]*c for i,c in body)<rhs for body,rhs in new),'surviving returned point')
    return new


def run(root, data, fit, stage='main'):
    total,grant,last = BUDGET[stage]
    out = root/stage
    out.mkdir(exist_ok=not fit)
    limits,_ = incoming(data)
    parent = {int(r['rank']):key(r) for r in limits}
    s = model(data)
    prior = Memory(data/A28/'cuts/first/memory.tsv',None)
    paid = transfer(root,data,s.b,not fit or stage!='main')
    join = Join(s.b)
    prices = stream(out/'prices.tsv',SEED,fit)
    points = stream(out/'points.tsv',POINT,fit)
    columns = dict(visits=RESULT, support=CUT, quartets='rank wave '+QUARTET, cases=CASES,
                   initial=INITIAL, offers=OFFER, bank=BANK, probes=PROBE, joined=JOIN)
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
        prev,old = restore(data/A31,s,g,p,prior,n,index,bank,cover)
        if stage=='carry':
            prev,cost = replay_first(root,s,p,prior,n,index,bank,cover,prev)
            old += cost
        inherited = len(bank)
        for row in bank:
            logs['bank'].add((n,0,'inherited',terms(dict(row[0])),row[1]))
        for row in paid[n]:
            install(row,'transfer')
        logs['initial'].add((n,*s.k,old,cover.closed,len(cover.stack),
                             int(cover.terminal is not None),inherited,len(bank)-inherited))
        pay('setup')
        used = 0
        for wave in range(1,last+1):
            if cover.terminal is not None:
                cpu,wall = process_time_ns(),monotonic_ns()
                x = physical(s,cover.terminal)
                start = len(bank)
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
                                    len(fresh)+len(joined),len(bank)-start))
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
