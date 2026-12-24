"""Wave 19. Compare live arithmetic queues before joining independent exclusions."""
from argparse import ArgumentParser
from collections import Counter
import heapq
from pathlib import Path
from types import SimpleNamespace
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, Proof, Screen, table
from a23_assemble import PATH,describe
from a23_overlay import FILTER
from a23_priority import load,save
from a23_signed import audit,volume
from a25_assemble import disjoint,subset
from a26_assemble import Counts
from a26_focus import refine

PREV = 'larch3-A26-B26.aSa3Lwr5/proof/refresh'
DEPTH = 4
ARMS = (('open',0),('cap24',24),('cap12',12),('scaled',0),('density',0))
MAX_STEPS, TARGET = 640,24576
TRACE = 'id box piece path visit incoming branch pivot cells closures screens queries terms before after largest next_terms'
ORDER = 'arm step id remaining'


def inputs(data):
    src = data/PREV
    pin(src/'filters.tsv','f1296c8940c0dc86de26b9fd7cab89874d5eb29f279e2f4be80587f328aa8dab')
    pin(src/'leaves-19.tsv','2f4738b1686a1079c0ce30cb2620e0453003c78abdb232e2b15e9f8ba92e1bc5')
    pin(src/'origins-19.tsv','316927035dac848d5b0ad3e371975e26803e80d5f983baa795f0ca5dd00ea565')
    source = load(src,19)
    counts = Counts()
    filters = counts.index(src/'filters.tsv')
    check(filters.keys()=={k for k,t in source.items() if t[-2]},'bad signed index')
    return source,counts,filters


def experiment(data):
    proof = Proof(data)
    return SimpleNamespace(bank=SimpleNamespace(proof=proof,screen=Screen(proof,47)),
                           targets=sorted({x for opts in proof.single.values() for g in opts for x in g}))


def priority(arm,total,largest,terms):
    if arm=='scaled':
        return largest**2//(terms+4)
    if arm=='density':
        return largest//(terms+4)
    return total


def lead(group):
    if not group:
        return 0,0
    _,p,m = group[min(group,key=lambda path:(-group[path][-1],path))]
    return m,len(p)


def start_node(source,counts,filters,k):
    v,_,_,label,m = source[k]
    poly = filters[k] if label else {v[:2]:1}
    check(counts.volume(poly)==m and all(subset(p,v) for p in poly),'bad parent')
    return {'':(v[:2],poly,m)}


def install(q,k,v,m,group,final,used,delimiter):
    disjoint([s for s,p,n in group.values()])
    check(sum(n for s,p,n in group.values())<=m,'budget exceeded')
    for path,(signs,p,n) in sorted(group.items()):
        x = (*k[:2],k[2]+delimiter+path)
        raw = audit(*signs)
        check(x not in final and raw==independent(297,*signs)
              and subset(signs,v) and all(subset(z,signs) for z in p)
              and 0<n==volume(p)<=min(m,raw),'invalid branch')
        cells = q.bank.proof.panel.profile(*signs).max_cells
        if n<raw:
            used[x] = p
        final[x] = (*signs,raw,cells),k,None,x if n<raw else None,n


def store(root,level,counts,final,used):
    save(root,level,final)
    table(root/'filters.tsv',FILTER,(r for k in sorted(used) for r in counts.rows(k,used[k])))
    for k in used:
        check(counts.volume(used[k])==final[k][-1],'stored count')
    check(load(root,level)==final,'storage round trip')


def run(root,data):
    source,counts,filters = inputs(data)
    q = experiment(data)
    start = sum(t[-1] for t in source.values())
    rows,sequence = [],[]
    # A schedule can request only the next step from its own history.
    # A longer prefix held by another schedule never enters its priority.
    chart,serial = {},{}
    for arm,cap in ARMS:
        heap = []
        for k,r in source.items():
            n,m = len(filters.get(k,{})),r[-1]
            if cap and n>cap:
                continue
            heap.append((-priority(arm,m,m,n or 1),-m,k,1,m,n or 1))
        heapq.heapify(heap)
        total,step,spent = start,0,0
        while step<MAX_STEPS and spent<TARGET and heap:
            _,_,k,j,before,incoming = heapq.heappop(heap)
            step += 1
            if (k,j) not in serial:
                group = start_node(source,counts,filters,k) if j==1 else chart[k]
                check(sum(t[-1] for t in group.values())==before and lead(group)[1]==incoming,'bad input')
                stats = refine(q,group)
                left = sum(t[-1] for t in group.values())
                check(0<=left<=before,'increasing residual')
                rows.append((len(rows)+1,*k,j,incoming,*stats,before,left,*lead(group)))
                serial[k,j] = len(rows)
                chart[k] = group
                if len(rows)%16==0:
                    print(arm,step,len(rows),spent,total/start,flush=True)
            index = serial[k,j]
            work,old,left,large,n = rows[index-1][-5:]
            check(before==old and incoming==rows[index-1][5],'stale continuation')
            total -= old-left
            spent += work
            sequence.append((arm,step,index,total))
            if left and j<DEPTH:
                heapq.heappush(heap,(-priority(arm,left,large,n),-source[k][-1],k,j+1,left,n))
        print('done',arm,step,len(rows),spent,total/start,flush=True)
        table(root/'acquired.tsv',TRACE,rows)
        table(root/'order.tsv',ORDER,sequence)

    final,used = {},{}
    for k,(v,_,_,label,m) in source.items():
        check('+' not in k[2],'reserved delimiter')
        if k not in chart:
            if label:
                used[k] = filters[k]
            final[k] = v,k,None,label,m
        else:
            install(q,k,v,m,chart[k],final,used,'+')
    total = sum(v[-1] for v in final.values())
    check(total<=min(r[-1] for r in sequence),'lost a prefix')
    table(root/'stages.tsv',PATH,[describe('A26',source),describe('queue',final)])
    store(root,20,counts,final,used)
    print('physical',len(rows),'parents',len(chart),'factor',start/total)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    a=p.parse_args()
    run(a.root,a.data)
