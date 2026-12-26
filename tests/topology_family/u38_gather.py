"""Verify every distinct probe response by literal restriction and physical insertion."""
from collections import Counter,defaultdict
from contextlib import redirect_stdout
from itertools import combinations
import json
import os
from pathlib import Path
import subprocess as sp
import sys
from campaign import table
from optimal import check
from u30_run import rows
from u36_probes import FOREST,LEAVES,MASK,direct,ORIGINAL,SWAP,JOINT
from u37_probes import encode,BASE,HERE

REPAIR=[tuple(q)if isinstance(q,list)else q for q in json.loads((HERE/'u37_fitted.json').read_text())['added']]
PANELS={'staged':BASE,'joint':ORIGINAL+JOINT,'repair':BASE+REPAIR,'swap':ORIGINAL+SWAP}
EDITS=('free','three','cherry-plus','rotated')


def acquire(work,extra=(),tool=None,exact_mask=None):
    work.mkdir(parents=True,exist_ok=True)
    if tool is None:
        tool=work/'gather'
        (work/'u38_legacy.hpp').write_text((HERE/'u36_probes.cpp').read_text().split('struct Value{')[0])
        sp.run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++20','-Wall','-Wextra','-Werror',
                '-I',work,HERE/'u38_gather.cpp','-o',work/'gather'],check=True)
    with (work/'inputs.txt').open('w')as dest,redirect_stdout(dest):
        encode(REPAIR+list(extra))
    with (work/'inputs.txt').open()as src,(work/'histogram.txt').open('w')as dest:
        sp.run([tool]+([] if exact_mask is None else [str(exact_mask)]),stdin=src,stdout=dest,check=True)

def traversal(tree):
    order=[]
    def visit(mask):
        if mask.bit_count()>1:
            upper=max((a for a in tree if a!=mask and mask&a==a),key=int.bit_count,default=mask&-mask)
            for x in sorted([upper,mask^upper],key=lambda v:v&-v):
                visit(x)
        order.append(mask)
    visit(MASK)
    check(len(order)==189 and set(order)==set(tree).union(LEAVES),'unphysical tree')
    return order


VISITS=[traversal(t)for t in FOREST]


def edited(i,phase,a,b,c,e):
    x,y,z=LEAVES[a],LEAVES[b],LEAVES[c]
    cut=x|y|z
    pair=x|y
    t=FOREST[i]
    parent=next((v for v in (pair,x|z,y|z) if v in t),None)
    kind=0 if parent is None else 3 if parent!=pair else 1 if cut in t else 2
    check(kind==phase and cut.bit_count()==3 and 0<=e<183,'wrong move')
    core=list(dict.fromkeys(v&~cut for v in VISITS[i] if v&~cut))
    check(len(core)==183,'wrong residual')
    edge=core[e]
    name=frozenset({pair,cut,edge|cut} | {v|cut if edge!=v and edge&v==edge else v
                                          for v in core if v.bit_count()>1})
    check(len(name)==94 and MASK in name and name not in FOREST,'not a new name')
    return name


def series(work,tag):
    for line in (work/'histogram.txt').read_text().splitlines():
        key,*v=line.split()
        if key==tag:
            yield tuple(map(int,v))


def repair(work,dest):
    from u37_repair import compress,minimum,bits
    paid=PANELS['repair']
    menu=list(dict.fromkeys(ORIGINAL+SWAP+BASE+JOINT+REPAIR))
    demands=[]
    edits=[]
    seen=set()
    for i,phase,code,count,a,b,c,e in series(work,'failure'):
        t=edited(i,phase,a,b,c,e)
        check(t not in seen and direct(t,menu)==code and phase==0,'bad failure')
        seen.add(t)
        observed=direct(t,paid)
        j,=[k for k,u in enumerate(FOREST)if k!=i and (observed^direct(u,paid)).bit_count()<3]
        gap=3-(observed^direct(FOREST[j],paid)).bit_count()
        demands.append((i,j,t,gap))
        edits.append((i,j,a,b,c,e,observed,gap))
    check(len(demands)==sum(r[-1]for r in series(work,'total')) and seen,'duplicate or lost failure')
    print(len(demands),Counter(q[-1]for q in demands),flush=True)
    types,stat=compress(demands,paid)
    print(stat,flush=True)
    added,proof=minimum(demands,types)
    print(proof,added,flush=True)
    # First try an integral packing of pairwise disjoint supply sets.
    masks=[0]*len(demands)
    for k,m in enumerate(types):
        for j in bits(m):
            masks[j]|=1<<k
    selected=[]
    used=0
    for i in sorted(range(len(masks)),key=lambda i:(-demands[i][-1],masks[i].bit_count(),i)):
        if not (masks[i]&used):
            selected.append(i)
            used|=masks[i]
    lower=sum(demands[k][-1]for k in selected)
    print('packing',lower,selected,flush=True)
    independent(dest,paid,demands,len(added))
    control=[]
    for k,(i,j,t,d) in enumerate(demands):
        delta=direct(t,added)^direct(FOREST[j],added)
        check(delta.bit_count()>=d,'unsettled comparison')
        control.append((*edits[k],delta,int(k in selected)))
    table(dest/'gather-failures.tsv','source against a b c edge answer deficit repair packed',control)
    table(dest/'gather-proof.tsv','clade triple positive patterns greedy '+' '.join(proof[0]),
          [(*(stat[k]for k in 'clade triple positive patterns'.split()),lower,*p.values())for p in proof])
    table(dest/'gather-added.tsv','position kind physical',
          [(i,'clade'if type(a)==int else 'triple',','.join(str(v)for v in ([a]if type(a)==int else a)))
           for i,a in enumerate(added)])
    return added

def independent(dest,paid,demands,cost):
    # A rational packing, scaled by seven. The fit is untrusted. Check it
    # directly on physical clades and the definition of a rooted triple.
    import numpy as np
    weights={258:7,260:4,268:2,342:1,382:3,398:1,407:2,477:1}
    triples=[(a,b,c)for a,b in combinations(range(len(LEAVES)),2)for c in range(len(LEAVES))
             if c not in (a,b)and (LEAVES[a],LEAVES[b],LEAVES[c])not in paid]
    a,b,c=np.array(triples,dtype=np.int16).T
    def resolved(tree):
        ordered=sorted(tree,key=int.bit_count)
        contains=np.array([[bool(x&u)for u in ordered]for x in LEAVES])
        parent=(contains[:,None,:]&contains[None,:,:]).argmax(axis=2)
        return ~contains[c,parent[a,b]]
    clades=Counter()
    loads=np.zeros(len(triples),dtype=np.int16)
    rows=[]
    for k,w in weights.items():
        i,j,t,d=demands[k]
        other=FOREST[j]
        for x in t^other:
            if x not in paid:clades[x]+=w
        loads+=w*(resolved(t)^resolved(other))
        rows.append((k,i,j,d,w,d*w))
    total=sum(x[-1]for x in rows)
    top=max(clades.values()),int(loads.max())
    check(max(top)<=7 and 7*(cost-1)<total<=7*cost,'invalid lower certificate')
    table(dest/'gather-dual.tsv','index source against deficit weight paid capacity max_clade max_triple',
          [(*r,7,*top)for r in rows])


class Damage:
    def __init__(self,questions):
        self.by_tip=[sum(1<<j for j,q in enumerate(questions)
                      if v&(q if type(q)==int else sum(q))) for v in LEAVES]
        self.bundles=list(dict.fromkeys(self.by_tip))
        self.known={}
        self.unknown={}
        self.letters={}

    def risks(self,delta):
        if delta not in self.known:
            tails=[delta&~q for q in self.bundles]
            self.known[delta]=min(map(int.bit_count,tails))
            self.letters[delta]=sum(not (delta&~q)for q in self.by_tip)
            # If one corrupted tip is unknown, the two explanations of the
            # same answers can have two different failed tips. Their error
            # balls overlap exactly on coverage by the union of two bundles.
            self.unknown[delta]=any(not (v&~q)for v in tails for q in self.bundles)
        return self.known[delta],self.unknown[delta]

    def assess(self,deltas):
        gap=min(map(int.bit_count,deltas))
        hits=[self.risks(d)for d in deltas]
        remains=min(x[0]for x in hits)
        hidden=any(x[1]for x in hits)
        return gap,remains,int(hidden)


def grade(work,dest,extra=()):
    from io import StringIO
    from math import comb
    filetag='gather43' if extra else 'gather'
    panels=dict(PANELS,repair=PANELS['repair']+list(extra))
    with redirect_stdout(StringIO()):
        menu=encode(REPAIR+list(extra))
    masks={k:sum(1<<menu.index(q)for q in v)for k,v in panels.items()}
    codes=dict(series(work,'base'))
    check(codes=={i:direct(t,menu)for i,t in enumerate(FOREST)},'wrong originals')
    damage={k:Damage(menu)for k in panels}
    original=[]
    remaining={}
    for k,mask in masks.items():
        def dist(i,j):
            return (codes[i]^codes[j])&mask
        for i,j in combinations(range(5),2):
            diff=dist(i,j)
            result=damage[k].assess([diff])
            original.append((k,i,j,diff,*result,damage[k].letters[diff]))
        for source in range(5):
            remaining[k,source]=damage[k].assess([dist(i,j)for i,j in combinations(range(5),2)
                                                if source not in (i,j)])
    table(dest/f'{filetag}-original.tsv','menu left right diff distance known_remaining unknown_overlap erasing_tips',original)
    all_codes=[]
    totals=Counter()
    risks=Counter()
    examples={}
    vulnerable=Counter()
    sampled=set()
    for i,phase,ans,count,a,b,c,e in series(work,'code'):
        check((i,phase,ans)not in sampled and count>0,'duplicate response')
        sampled.add((i,phase,ans))
        tree=edited(i,phase,a,b,c,e)
        check(direct(tree,menu)==ans,'wrong graft answer')
        totals[phase]+=count
        item=(i,phase,ans,count,a,b,c,e)
        all_codes.append(item)
        for k,mask in masks.items():
            ds=[(ans^v)&mask for j,v in codes.items()if i!=j]
            dist,known,hidden=damage[k].assess(ds)
            d,l,h=remaining[k,i]
            for label,grades in (('changed',(dist,known,hidden)),('all',(min(d,dist),min(l,known),max(h,hidden)))):
                key=(phase,k,label,*grades)
                risks[key]+=count
                examples.setdefault(key,(i,a,b,c,e,ans))
            if k=='repair' and not known:
                for tip,z in enumerate(damage[k].by_tip):
                    if any(not (diff&~z)for diff in ds):vulnerable[phase,tip]+=count
    prior=rows(HERE.parents[1]/'publication/A37-B37/u37-probes.tsv')[-3:]
    summary=[]
    def count(phase,k,label,pred):
        return sum(f for (v,key,g,d,r,h),f in risks.items()
                   if (v,key,g)==(phase,k,label)and pred(d,r,h))
    panel=list(series(work,'total'))
    check(len(panel)==4 and sum(a+b for p,a,b,_ in panel)==5*comb(95,3)*3*183,'missing movement')
    for phase,num,excluded,failed in panel:
        check(num==totals[phase] and failed==count(phase,'repair','all',lambda d,r,h:d<3),'wrong total')
        for k in masks:
            for label in ('changed','all'):
                hist=[count(phase,k,label,fn)for fn in (
                    lambda d,r,h:True,lambda d,r,h:d==0,lambda d,r,h:d<=1,lambda d,r,h:d<=2,
                    lambda d,r,h:d<=3,lambda d,r,h:d<=4,lambda d,r,h:r==0,
                    lambda d,r,h:r<=2,lambda d,r,h:h)]
                check(hist[0]==num and hist[6]<=hist[8],'damaged counts')
                summary.append((EDITS[phase],k,label,len(panels[k]),excluded,*hist))
                if phase and label=='all':
                    check(prior[phase-1]['edit']==EDITS[phase] and
                          int(prior[phase-1]['raw'])==num and int(prior[phase-1]['excluded'])==excluded and
                          int(prior[phase-1][('repaired'if k=='repair'else k)+'_raw'])==hist[3],
                          'lost cherry control')
    table(dest/f'{filetag}-summary.tsv','edit menu comparison bits excluded events equal missing1 wrong1 mixed wrong2 '
          'tip_missing tip_missing_wrong tip_wrong',summary)
    table(dest/f'{filetag}-bins.tsv','edit menu comparison distance residual overlap events source a b c edge answers',
          [(EDITS[p],*k,risks[(p,*k)],*examples[(p,*k)])for p,*k in sorted(risks)])
    table(dest/f'{filetag}-tip.tsv','edit tip leaf failures',[(EDITS[p],j,hex(v),vulnerable[p,j])
          for p in range(4)for j,v in enumerate(LEAVES)])
    print('checked',len(all_codes),'literal response representatives',sum(totals.values()),'edits',flush=True)


if __name__=='__main__':
    folder,out=map(Path,sys.argv[1:3])
    if len(sys.argv)==3:
        acquire(folder)
    grade(folder,out)
    added=repair(folder,out)
    expanded=folder/'expanded'
    acquire(expanded,added,folder/'gather')
    grade(expanded,out,added)
    check(not any(r[-1]for r in series(expanded,'total')),'insufficient extra questions')
