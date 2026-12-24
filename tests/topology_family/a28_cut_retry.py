"""Reprice unresolved integer searches after adding exact support cuts."""
from argparse import ArgumentParser
from collections import defaultdict
from fractions import Fraction
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import CAP,DEN,parse_terms
from a20_separate import UNIT
from a26_lift_reserve import BRANCH,RESULT
from a27_lift_reserve import attempt
from a27_modes_base import current
from a28_cut_branch import Memory, POINT, PANEL, stream, witness
from a28_cut_support import Support, CUT

WAVES = 4
HEADER = 'position rank box piece path wave input unary joint disjunction violated rows nodes pivots strict integral'


def partitions(src, ids):
    """Use only the completed prefix up to this point in the price stream."""
    for r in records(src/'branches.tsv',BRANCH.split()):
        if int(r['rank']) not in ids:
            break
        yield [r[c] for c in BRANCH.split()]


def run(src,data,part,fit):
    early = part=='first'
    work = src/part
    work.mkdir(exist_ok=True)
    s = current(work,data)
    if not fit:
        from a28_tight import install
        install(s.b)
    panel = list(records(src/'panel.tsv',PANEL.split()))
    prefix = {int(r['rank']) for r in panel[:32 if early else len(panel)]}
    table(work/'memory.tsv',BRANCH,partitions(src,prefix))
    prior = Memory(work/'memory.tsv',None)
    table(work/'gains.tsv','omit site branch observations gain mean shrunk',prior.details)
    pending = {}
    weak = set()
    for r in records(work/'memory.tsv'):
        key = int(r['rank']),r['bank']
        todo = pending.setdefault(key,{'0'})
        path = r['branch']
        check(path in todo,'non-partitioning prefix')
        todo.remove(path)
        if int(r['split']):
            todo.update((path+'L',path+'R'))
        if int(r['numerator'])+int(r['bonus'])<=CAP*DEN and not int(r['split']):
            weak.add(key)
    weak.update(k for k,todo in pending.items() if todo)
    closed = {k for k,_ in pending.keys()-weak}
    base = {int(r['rank']):r for r in records(src/'base.tsv')}
    initial = defaultdict(list)
    for r in records(src/'points.tsv',POINT.split()):
        n = int(r['rank'])
        if n in prefix:
            initial[n].append(parse_terms(r['vector']))
    trace = work/'support-prices.tsv'
    branches = stream(trace,BRANCH,fit)
    points = stream(work/'support-points.tsv',POINT,fit)
    if fit:
        cuts = stream(work/'cuts.tsv',CUT,True)
    else:
        claimed = defaultdict(list)
        for t in records(work/'cuts.tsv',CUT.split()):
            claimed[int(t['rank']),int(t['wave'])].append(t)
    log,detail = [],[]
    for z,item in enumerate(panel,1):
        if early != (z<=32):
            continue
        n = int(item['rank'])
        gap = CAP-Fraction(int(base[n]['numerator']),int(base[n]['denominator']))
        if gap<0 or n in closed:
            continue
        check((n,'memory') in weak,'missing branch run')
        probes = initial[n]
        if not probes and z>16:
            continue
        s.setup(n)
        if not probes:
            probes = [parse_terms(base[n]['witness'])]
            kind = 'fractional'
        else:
            kind = 'integral'
        guard = Support(s)
        bank = {}
        for wave in range(1,WAVES+1):
            start = len(bank)
            if fit:
                for x in probes:
                    for q,tag in guard.discover(x):
                        if q not in bank:
                            bank[q] = tag
                            cuts.writerow((n,wave,*tag))
            else:
                for row in claimed.pop((n,wave),()):
                    q = guard.replay(row)
                    check(q not in bank,'duplicate row')
                    bank[q] = tuple(row[c] for c in CUT.split()[2:])
            fresh = list(bank)[start:]
            joint = sum(bank[q][1]!='-' for q in fresh)
            split = sum(bank[q][2]!='-' for q in fresh)
            loss = lambda x,q: sum(x.get(i,0)*v for i,v in q[0]) < q[1]*UNIT
            separated = sum(any(loss(x,q) for q in fresh) for x in probes)
            check(all(bank[q][1]=='-' or any(loss(x,q) for x in probes) for q in fresh),
                  'conditional cut without violation')
            head = (z,n,*s.k,wave,kind,len(fresh)-joint,joint,split,separated,len(bank))
            if not fresh or (wave>1 and not separated):
                log.append((*head,0,0,0,0))
                break
            cap = 191 if early else 127
            out = {}
            bank_id = f'support-{wave}'
            result = attempt(n,gap,s,bank_id,list(bank),cap,branches,fit,prior,out)
            detail.append(result)
            found = int(not result[-1] and result[9]<cap)
            log.append((*head,result[9],result[11],result[-1],found))
            print(*log[-1],flush=True)
            if not found:
                break
            x = witness(n,bank_id,s,list(bank),fit,points,out,trace)
            probes = [{i:v*UNIT for i,v in x.items()}]
            kind = 'integral'
    if not fit:
        check(not claimed and next(branches,None) is None and next(points,None) is None,
              'unused support receipt')
    table(work/'results.tsv',RESULT,detail)
    table(work/f'd10-cuts-{part}.tsv',HEADER,log)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('src',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('part',choices=['first','later'])
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    run(a.src,a.data,a.part,a.fit)
