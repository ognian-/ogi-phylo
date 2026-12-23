"""One bounded arithmetic continuation after joining all A26 parent licences."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from types import SimpleNamespace
from a19_binary import independent
from a19_repack import ARCHIVES, check, Proof, Screen, table
from a23_assemble import PATH,describe
from a23_overlay import FILTER
from a23_priority import load,save
from a23_signed import audit,volume
from a24_search import rank
from a25_assemble import disjoint,subset
from a26_assemble import Counts
from a26_focus import refine

DEPTH = 4
TERM_LIMIT = 12
PANEL = 128
BUDGET = 384
ARMS = (('global',1,BUDGET),('local',1,2*PANEL),('batch16',16,2*PANEL),('breadth',PANEL,2*PANEL))
TRACE = 'id box piece path visit branch pivot cells closures screens queries terms before after'
BILL = 'closures screens queries terms'
ORDER = 'arm step id box piece path visit remaining'
SUMMARY = 'arm steps parents revisits closed '+BILL+' before after'


def run(root,data):
    work = root/'refresh'
    work.mkdir()
    source = load(root,18)
    counts = Counts()
    filters = counts.index(root/'filters.tsv')
    check(filters.keys()=={k for k,t in source.items() if t[-2]},'bad signed index')
    proof = Proof(data)
    q = SimpleNamespace(bank=SimpleNamespace(proof=proof,screen=Screen(proof,47)),
                        targets=sorted({x for opts in proof.single.values() for g in opts for x in g}))
    order = [k for k in rank(source) if len(filters.get(k,{}))<=TERM_LIMIT]
    start = sum(t[-1] for t in source.values())
    rows,sequence,summaries = [],[],[]
    chart,serial = {},{}
    for arm,width,budget in ARMS:
        eligible = order if arm=='global' else order[:PANEL]
        live = {k:source[k][-1] for k in eligible}
        depth,bill = Counter(),Counter()
        total,step = start,0
        while step<budget:
            batch = sorted((k for k in eligible if live[k] and depth[k]<DEPTH),key=lambda k:-live[k])[:width]
            check(batch,'exhausted continuation')
            for k in batch[:budget-step]:
                step += 1
                j = depth[k]+1
                if (k,j) not in serial:
                    if not depth[k]:
                        v,_,_,label,m = source[k]
                        poly = filters[k] if label else {v[:2]:1}
                        check(counts.volume(poly)==m and all(subset(p,v) for p in poly),'bad parent')
                        group = {'':(v[:2],poly,m)}
                    else:
                        group = dict(chart[k,j-1])
                    stats = refine(q,group)
                    left = sum(t[-1] for t in group.values())
                    check(0<=left<=live[k],'increasing residual')
                    rows.append((len(rows)+1,*k,j,*stats,live[k],left))
                    serial[k,j] = len(rows)
                    chart[k,j] = group
                    if len(rows)%16==0:
                        print(arm,step,len(rows),total/start,flush=True)
                index = serial[k,j]
                row = rows[index-1]
                check(live[k]==row[-2],'stale continuation')
                total -= live[k]-row[-1]
                live[k] = row[-1]
                bill.update(dict(zip(BILL.split(),row[-6:-2],strict=True)))
                depth[k] = j
                sequence.append((arm,step,index,*k,j,total))
                if step%16==0:
                    summaries.append((arm,step,len(depth),step-len(depth),sum(not m for m in live.values()),
                                      *(bill[f] for f in BILL.split()),start,total))
    table(work/'acquired.tsv',TRACE,rows)
    table(work/'order.tsv',ORDER,sequence)
    steps = Counter()
    for k,j in chart:
        steps[k] = max(steps[k],j)
    final,used = {},{}
    for k,(v,_,_,label,m) in source.items():
        if k not in steps:
            if label:
                used[k] = filters[k]
            final[k] = v,k,None,label,m
            continue
        group = chart[k,steps[k]]
        disjoint([s for s,p,n in group.values()])
        for path,(signs,p,n) in sorted(group.items()):
            x = (*k[:2],k[2]+'!'+path)
            raw = audit(*signs)
            check(x not in final and x not in source and raw==independent(297,*signs)
                  and subset(signs,v) and all(subset(z,signs) for z in p)
                  and 0<n==volume(p)<=min(m,raw),'invalid refreshed branch')
            cells = proof.panel.profile(*signs).max_cells
            if n<raw:
                used[x] = p
            final[x] = (*signs,raw,cells),k,None,x if n<raw else None,n
    total = sum(v[-1] for v in final.values())
    check(total<=min(r[-1] for r in summaries),'lost a prefix')
    summaries.append(('all',len(rows),len(steps),len(rows)-len(steps),
                      sum(not chart[k,d] for k,d in steps.items()),
                      *(sum(r[i] for r in rows) for i in range(-6,-2)),start,total))
    table(root/'d10-refresh.tsv',SUMMARY,summaries)
    table(root/'d10-final.tsv',PATH,[describe('parent',source),describe('refreshed',final)])
    save(work,19,final)
    table(work/'filters.tsv',FILTER,(r for k in sorted(used) for r in counts.rows(k,used[k])))
    for k in used:
        check(counts.volume(used[k])==final[k][-1],'stored count')
    check(load(work,19)==final,'storage round trip')
    ledger = []
    for b in sorted({k[0] for k in source}):
        old = [k for k in source if k[0]==b]
        new = [k for k in final if k[0]==b]
        ledger.append((b,len(old),sum(k in steps for k in old),len(new),sum(len(used.get(k,{})) for k in new),
                       sum(source[k][-1] for k in old),sum(final[k][-1] for k in new)))
    table(root/'d10-final-boxes.tsv','box roots visited regions terms before effective',ledger)
    print('eligible',len(order),'parents',len(steps),'physical work',len(rows),'regional factor',start/total)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    a=p.parse_args()
    run(a.root,a.data)
