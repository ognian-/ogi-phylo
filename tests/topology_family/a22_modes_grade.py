"""Audit the A22 seal, form child decisions and measure transfer."""
from collections import Counter, defaultdict
from pathlib import Path
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_allpairs import violated
from a20_coherence import literal
from a20_crossprice import Atlas
from a20_separate import UNIT, verify_primal
from a21_modes import BUDGET, FORMAT, METHODS, NULLS, Supports, digest, rank
from a21_modes_grade import (ALL, Origin, checkpoints, effects, report, row_gaps, select, selective)
from a22_modes import (PREVIOUS, METERS, CHILD_METHODS, append, combine, location, lottery, read_panel)

SEAL = '9a3af4447d6032af799525a4dd52e0129ea8da86e37e7160353becc141685c87'
TYPES = ('in_bank','reprice','joined','joined_reprice','hidden','hidden_reprice')


def read_orders(path):
    menus = defaultdict(list)
    for r in records(path,FORMAT.split()):
        p, m, k = int(r['parent']),r['method'],int(r['rank'])
        ids = tuple(r['event'+str(j)] for j in (1,2,3))
        if not k:
            check(ids == ('-',)*3 and (p,m) not in menus, 'false dummy')
            menus[p,m] = []
            continue
        triple = tuple(map(int,ids))
        check(tuple(sorted(set(triple))) == triple, 'bad order')
        seq = menus[p,m]
        check(k == len(seq)+1 and k<=BUDGET and triple not in seq,'invalid rank')
        seq.append(triple)
    return dict(menus)


def validate(data,run,out):
    pin(out/'seal.sha256',SEAL)
    for line in (out/'seal.sha256').read_text().splitlines():
        h, tag = line.split()
        group, _, name = tag.rpartition('/')
        paths = {'':out, 'code':Path(__file__).parent, 'proof':run/'proof', 'A21':data/PREVIOUS}
        pin(paths[group]/name,h)
    old, ordered, points = read_panel(data,run/'proof/parents.tsv')
    banks = defaultdict(set)
    for r in records(out/'features.tsv'):
        p = int(r['parent'])
        ids = tuple(int(r[k]) for k in ('i','j','k'))
        check(ids not in banks[p] and tuple(sorted(set(ids)))==ids and int(r['hub']) in ids,'candidate mismatch')
        banks[p].add(ids)
    menus = read_orders(out/'lock.tsv') | read_orders(out/'extra.tsv')
    draws = read_orders(out/'draws.tsv')
    for p,r in enumerate(records(out/'work.tsv'),1):
        check(int(r['parent'])==p and location(r)==ordered[p-1] and int(r['offers'])==len(banks[p]),'bank size')
        for m in ALL:
            seq = menus[p,m]
            check(set(seq)<=banks[p] and len(seq)==min(BUDGET,len(banks[p])),'incomplete order')
        for j in range(NULLS):
            check(draws[p,'draw'+str(j)]==lottery(p,j,menus[p,'direct']),'lottery drift')
    check(len(menus)==96*len(ALL) and len(draws)==96*NULLS,'forecast size')
    return old, ordered, points, banks, menus


def save(out, run, name, files, inputs):
    fields = ['seal.sha256', *files]
    with (out/(name+'.sha256')).open('w') as stream:
        for path in fields:
            print(digest(out/path),' modes/'+path,file=stream)
        for tag in inputs:
            print(digest(run/tag),' '+tag,file=stream)


def ensure_claims(atlas, signs, row):
    cond = Conditions(atlas.b,*signs[:2])
    cond.strengthen()
    point = verify_primal(atlas.b,cond,row['witness'])
    check(not violated(atlas,cond,point),'unsatisfied pair relaxation')
    return cond,point


def matched(data,run,out,old,parents):
    """Diagnostic all-pairs fits on pre-split parents only."""
    problem = Atlas(Bank(data))
    supports = Supports(problem)
    rows = list(records(run/'forecast/parent-pairs.tsv'))
    check([(int(r['parent']),location(r)) for r in rows] == list(enumerate(parents,1)), 'wrong control signs')
    costs, menus, bank = [], [], []
    for r in rows:
        k, p = location(r), int(r['parent'])
        if r['strict'] == '1':
            check(r['witness']=='-', 'inconsistent dual')
            continue
        cond,point = ensure_claims(problem, old[k], r)
        ranking, detail = rank(supports,cond,point,p)
        for m in METHODS:
            append(menus,(p,*k),m,ranking[m])
        gap = row_gaps(problem,point)
        for item in detail:
            ids = item[1:4]
            bank.append((p,*ids,UNIT-sum(gap[i] for i in ids)))
        costs.append((p,*k,*(supports.last[f] for f in METERS.split())))
        print('matched',p,len(detail),flush=True)
    table(out/'matched-bank.tsv','parent i j k deficit',bank)
    table(out/'matched-order.tsv',FORMAT,menus)
    table(out/'d10-modes-matched-work.tsv','parent box piece path '+METERS,costs)
    save(out,run,'matched',['matched-bank.tsv','matched-order.tsv','d10-modes-matched-work.tsv'],
         ['forecast/parent-pairs.tsv'])


def grade(data,run,out,old,parents,witnesses,candidates,menus):
    """Observe child signs and their control witnesses only after the parent seal."""
    new = ledger(run/'proof',12)
    path = run/'forecast/control.tsv'
    selected = {i:k for i,parent in enumerate(parents,1) if (k:=select(parent,new,old)) is not None}
    atlas = Atlas(Bank(data))
    supports = Supports(atlas)
    audit, decisions, bank, work = [], [], [], []
    panels, boxes, masses = defaultdict(dict), {}, {}
    for r in checkpoints(path,selected):
        if r['strict'] == '1':
            check(r['witness']=='-', 'strict all-pair point')
            continue
        p = int(r['parent'])
        before,k = parents[p-1],location(r)
        check(old[before][0]<=new[k][0] and old[before][1]<=new[k][1], 'non-nested signs')
        cond,point = ensure_claims(atlas,new[k],r)
        previous = Conditions(atlas.b,*old[before][:2])
        origin = Origin(supports,previous,parse_terms(witnesses[before]))
        hits, groups, reranked = effects(supports,cond,point,origin,candidates[p],p)
        future = combine({'direct':menus[p,'direct']},reranked,p)
        check(tuple(future)==CHILD_METHODS,'order changed')
        # A retained row can now be redundant or satisfied. Charge it
        # anyway. The physical price audit rechecks any paid support.
        child_only = set(future['direct']) | set(future['modes'])
        for ids in sorted(child_only):
            check(ids in hits, 'missing child violation')
            literal(atlas,cond,ids)
        for method, seq in future.items():
            append(decisions,(p,*k),method,seq)
        for ids in sorted(set().union(*future.values())-child_only):
            literal(atlas,previous,ids)
        for ids,v in sorted(hits.items()):
            bank.append((p,*ids,v,int(ids in candidates[p])))
        inherited = sum(v for ids,v in hits.items() if ids in candidates[p])
        tally = supports.last
        work.append((p,*k,*(tally[f] for f in METERS.split())))
        audit.append([p,*k,int(k!=before),len(candidates[p]),len(hits),*(groups[x] for x in TYPES),
                      sum(hits.values()),inherited,tally['tests'],tally['misses'],tally['disjoint']])
        for budget in (8,32):
            outcome = selective(menus,p,budget,hits)
            panels['all',budget][p] = outcome
            panels['changed' if k!=before else 'stationary',budget][p] = outcome
        boxes[p],masses[p] = k[0],new[k][2]
        print('child',p,groups['in_bank'],len(hits),flush=True)
    report(out,panels,boxes,masses,audit)
    table(out/'d10-modes-child-work.tsv','parent box piece path '+METERS,work)
    table(out/'child-bank.tsv','parent i j k deficit inherited',bank)
    table(out/'after.tsv',FORMAT,decisions)
    files = [f'd10-modes-{x}.tsv' for x in ('coverage','ranks','controls','summary','child-work')]
    save(out,run,'results',['after.tsv','child-bank.tsv',*files],['proof/leaves-12.tsv','forecast/control.tsv'])
    print('child decisions',digest(out/'after.tsv'))


if __name__ == '__main__':
    data,run,out = map(Path,sys.argv[2:])
    receipts = validate(data,run,out)
    if sys.argv[1]=='grade':
        grade(data,run,out,*receipts)
    elif sys.argv[1]=='matched':
        matched(data,run,out,*receipts[:2])
    else:
        check(sys.argv[1]=='check','unknown task')
        print('verified 96 sealed parent menus')
