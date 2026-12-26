"""Verify the common-tip panels on every physical move. Shrink the bank.

A known erasure requires one remaining difference for every address.
To require Hamming distance d also, whenever a proposed solution has
fewer than d bits on a row it has to buy at least one of the others.
Each such clause is necessary for every feasible solution. Therefore
a minimum hitting set passing the full test is a minimum within the pool.
"""
from functools import reduce
from itertools import combinations
from operator import or_
from pathlib import Path
import subprocess as sp
import sys
from optimal import check
from t29_live_open import save
from u30_run import rows
from u37_repair import minimum
from u38_gather import PANELS,edited
from u38_damage import bits,phase,covers,restrict,direct,FOREST,LEAVES
from u38_guards import index,build,encode,PAIRS


def shrink(seq,length):
    # Forbid every earlier row containing a bit absent here. A surviving
    # row is contained in the candidate and renders it redundant.
    kept=[]
    incidence=[0]*length
    full=(1<<length)-1
    live=0
    for x in sorted(seq,key=lambda v:(v.bit_count(),v)):
        check(x and not x&~full,'unsupported difference')
        choices=live
        v=x^full
        while v and choices:
            b=v&-v
            choices&=~incidence[b.bit_length()-1]
            v^=b
        if choices:continue
        for b in bits(x):incidence[b.bit_length()-1]|=live+1
        kept.append(x)
        live=2*live+1
    return kept


def losses(panel):
    return {sum(1<<l for l,q in enumerate(panel)if v&(q if type(q)==int else sum(q)))
            for v in LEAVES}


def fit(panel,demands,distance,history,prices):
    erased=losses(panel)
    requirements=shrink({m&~s for m in demands for s in erased},len(panel))
    loop=0
    while True:
        types={}
        for i in range(len(panel)):
            column=sum(1<<l for l,m in enumerate(requirements)if m>>i&1)
            if column:types.setdefault(column,[i])
        q,results=minimum([(1,)for _ in requirements],types)
        chosen=sum(1<<i for i in q)
        check(all(m&chosen for m in requirements),'missing requirement')
        wrong=[m&~chosen for m in demands if (m&chosen).bit_count()<distance]
        history.append(dict(pool=len(panel),distance=distance,step=loop,clauses=len(requirements),
                            selected=len(q),missed=len(wrong)))
        prices.extend(dict(pool=len(panel),distance=distance,step=loop,**r)for r in results)
        if not wrong:break
        before=len(requirements)
        requirements=sorted(set(requirements+wrong),key=lambda v:(v.bit_count(),v))
        check(len(requirements)>before and all(requirements),'no further cut')
        loop+=1
    return [panel[i]for i in sorted(q)]


def explicit(out,tool,label,panel,h,sweeps,clashes):
    check(len(panel)==len(set(panel)),'duplicate observation')
    price=sp.run([tool],input=encode(h,panel),text=True,stdout=sp.PIPE,check=True)
    total=0
    seen={}
    differences=[]
    found=set()
    for line in price.stdout.splitlines():
        task,*cols=line.split()
        if task=='delta':
            differences.append(int(cols[0]))
            continue
        i,*value=map(int,cols)
        if task=='original':
            check(i not in seen and direct(FOREST[i],panel)==sum(t<<(64*j)for j,t in enumerate(value)),
                  'original answers')
            seen[i]=0
        elif task=='checked':
            visits,removed,tests,bad=value
            check(seen[i]==bad and visits==75989824 and removed==11 and 0<tests<=visits,'edited panel')
            sweeps.append(dict(panel=label,questions=len(panel),hidden=h,source=i,
                          edits=visits,excluded=removed,comparisons=tests,ambiguous=bad))
            total+=visits
        else:
            check(task=='ambiguous' and h==2,'failed known erasure')
            a,b,c,e,k,targets=value
            x,y,z=LEAVES[a],LEAVES[b],LEAVES[c]
            v=x|y|z
            p=(x|y,x|z,y|z)[k]
            kind=phase(FOREST[i],v,p)
            first,second,other=[LEAVES.index(q)for q in (*bits(p),v^p)]
            tree=edited(i,kind,first,second,other,e)
            seen[i]+=1
            for j in range(len(FOREST)):
                if not targets>>j&1:continue
                key=i,j,v,p,e
                check(key in clashes and key not in found,'spurious ambiguity')
                for t in clashes[key]:
                    check(t.bit_count()==2 and restrict(tree,t)==restrict(FOREST[j],t)
                          and all(t&w for w in tree^FOREST[j]),'incomplete ambiguity')
                found.add(key)
    check(total==379949120 and len(seen)==5 and found==set(clashes),'incomplete physical census')
    check((h==1)==bool(differences)and all(a<b for a,b in zip(differences,differences[1:])),
          'unsorted differences')
    return differences

def run(out,tool):
    clashes={}
    for r in rows(out/'damage-failures.tsv'):
        key=(int(r['source']),int(r['target']),int(r['moved'],16),int(r['pair'],16),int(r['slot']))
        clashes.setdefault(key,[]).append(int(r['erased'],16))
    pool=index()
    eligible={p:covers(FOREST[p[0]],FOREST[p[1]],5) for p in PAIRS}
    history,prices,panels,stats,checks=[],[],[],[],[]
    def verify(tag,menu,h=1):
        for i,q in enumerate(menu):
            value=(q,)if type(q)==int else q
            panels.append(dict(panel=tag,index=i,kind='clade'if len(value)==1 else 'triple',
                               address=','.join(map(str,value))))
        raw=explicit(out,tool,tag,menu,h,checks,clashes if h==2 else {})
        if h==2:return
        demands=shrink(raw,len(menu))
        letters=losses(menu)
        values={(x&~v).bit_count()for x in demands for v in letters}
        mind=min(map(int.bit_count,demands))
        residual=min(values)
        check(residual>0,'unprotected known damage')
        stats.append(dict(panel=tag,size=len(menu),clades=sum(type(q)==int for q in menu),
                          raw=len(raw),minimal=len(demands),bundles=len(letters),
                          distance=mind,remaining=residual))
        print(tag,stats[-1],flush=True)
        return demands
    guard,one=build(1,pool,eligible)
    tiny=fit(guard,verify('guard',guard),1,history,prices)
    verify('known',tiny)
    extra=[]
    for r in rows(out/'gather-added.tsv'):
        q=tuple(map(int,r['physical'].split(',')))
        extra.append(q[0]if len(q)==1 else q)
    old=PANELS['repair']+extra
    combined=list(dict.fromkeys(old+tiny))
    joint=fit(combined,verify('union',combined),3,history,prices)
    verify('either',joint)
    check(stats[-1]['distance']>=3 and len(joint)<=len(old),'joint protection')
    second,two=build(2,pool,eligible)
    verify('unknown',second,2)
    save(out/'guards.tsv',[one,two])
    for name,value in [('panels',panels),('history',history),('proof',prices),('checks',checks),
                       ('results',stats)]:save(out/f'guards-{name}.tsv',value)


if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]))
