"""Verify the frozen questions, integer packing and three-leaf prices."""
from collections import Counter
import json
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from u37_probes import BASE,BANK,FOREST,HERE,LEAVES,MASK,PANELS,SWAP,ORIGINAL,decode,demands
from u36_probes import PHASES,direct
from u37_repair import compress,bits
from optimal import check
from t29_live_open import save
from a19_repack import records


def certify(rows,added,dest):
    types,stat=compress(rows,BASE)
    hits=[0]*len(rows)
    for k,(m,v) in enumerate(types.items()):
        for i in bits(m):
            hits[i]|=1<<k
    selected=[]
    used=0
    units=0
    for i in sorted(range(len(rows)),key=lambda i:(-rows[i][-1],hits[i].bit_count(),i)):
        if hits[i]&used:
            continue
        selected.append(i)
        used|=hits[i]
        units+=rows[i][-1]
    check(units==len(added),'packing cost')
    # Independently enumerate the physical questions using the minimal
    # containing named cluster, without the MRCA depth formula.
    triples=[(a,b,c) for a,b in combinations(range(len(LEAVES)),2) for c in range(len(LEAVES))
             if c not in (a,b) and (LEAVES[a],LEAVES[b],LEAVES[c]) not in BASE]
    a,b,c=np.array(triples,dtype=np.int16).T
    def resolved(T):
        members=sorted(T,key=int.bit_count)
        contains=np.asarray([[bool(x&u)for u in members]for x in LEAVES])
        parent=(contains[:,None,:]&contains[None,:,:]).argmax(axis=2)
        return ~contains[c,parent[a,b]]
    price=Counter()
    loads=np.zeros(len(triples),dtype=np.int16)
    rec=[]
    for i in selected:
        p,j,t,d=rows[i]
        z=FOREST[j]
        for x in t^z:
            if x not in BASE:
                price[x]+=1
        loads+=resolved(t)^resolved(z)
        rec.append(dict(index=i,source=p,against=j,demand=d,clades=','.join(format(x,'x') for x in sorted(t)),
            answered=','.join(str(k) for k,q in enumerate(added)if direct(t,[q])!=direct(z,[q]))))
    check(max(max(price.values()),loads.max())==1,'one answer can pay twice')
    save(dest/'u37-packing.tsv',rec)
    save(dest/'u37-questions.tsv',[dict(index=j,kind='clade'if type(a)==int else 'triple',
        name=','.join(format(x,'x')for x in ((a,)if type(a)==int else a)),
        separated=sum(direct(t,[a])!=direct(FOREST[b],[a])for _,b,t,_ in rows)) for j,a in enumerate(added)])


def edit(T,t,p):
    # Recover the moved clade by deletion on both trees. After
    # suppression every residual internal clade has to agree.
    for tri in sorted(x for x in t if x.bit_count()==3):
        a,=[v for v in t if v.bit_count()==2 and v&tri==v]
        b=next((v for v in T if v.bit_count()==2 and v&tri==v),None)
        if b is None or p!=(8 if a!=b else 6 if tri in T else 7):
            continue
        def strip(tree):
            return {v&~tri for v in tree if (v&~tri).bit_count()>1}
        if strip(T)==strip(t):
            return True
    return False


def report(src,dest):
    spec=json.loads((HERE/'u37_fitted.json').read_text())
    added=[tuple(q)if type(q)==list else q for q in spec['added']]
    panels=(*PANELS,BASE+added,ORIGINAL+SWAP)
    labels=('staged','joint','repaired','swap')
    menu=list(dict.fromkeys(BANK+added))
    rows=demands(src/'calibration.txt')
    check(rows==demands(src/'held.txt'),'lost physical comparisons')
    certify(rows,added,dest)
    prior=list(records(HERE.parents[1]/'publication/A36-B36/u36-probes.tsv'))
    phases=(*PHASES,'three','cherry-plus','rotated')
    hist=[]
    bins=[]
    total=Counter()
    bad=Counter()
    samples=Counter()
    seen=set()
    for line in (src/'held.txt').read_text().splitlines():
        tag,*values=line.split()
        p,*tail=map(int,values)
        if tag=='need':
            continue
        if tag=='base':
            check(p not in seen and tail==[direct(FOREST[p],menu)],'base response')
            seen.add(p)
        elif tag=='stage':
            excluded,repeat,old,n=tail
            check(p==len(hist)+1,'order')
            hist.append(dict(edit=phases[p-1],excluded=excluded,overlap=repeat,old_names=old,
                            new_names=n-(hist[-1]['total']if hist else 0),total=n))
        elif tag=='sample':
            i,answer,*key=tail
            t=decode(key)
            check(direct(t,menu)==answer and (p<=5 or edit(FOREST[i],t,p)),'held sample mismatch')
            samples[p]+=1
        else:
            check(tag=='bin','unknown event')
            mode,*dist,n=tail
            bins.append(dict(edit=phases[p-1],frame=('raw','unique','novel')[mode],
                            **dict(zip(labels,dist,strict=True)),count=n))
            total[p,mode]+=n
            for j,r in enumerate(dist):
                if r<3:
                    bad[p,mode,j]+=n
    check(len(seen)==5 and len(hist)==8,'incomplete acquisition')
    for p,r in enumerate(hist,1):
        a,b,c=(total[p,j]for j in range(3))
        check(a>=b and b-c==r['old_names']and c==r['new_names'] and samples[p]>0,'wrong union')
        r.update(raw=a,unique=b,duplicate=a-b,samples=samples[p])
        for j,k in enumerate(labels):
            for mode,name in enumerate(('raw','unique','novel')):
                key=k+'_'+name
                r[key]=bad[p,mode,j]
        if p<=5:
            check(not r['repaired_raw']and all(int(v)==r[k]for k,v in prior[p-1].items()
                if k in r and k!='edit'),'wrong repair or frozen control')
    A=sum(t.bit_count()==2 for z in FOREST for t in z)*93
    B=sum(t.bit_count()==3 for z in FOREST for t in z)
    check([r['excluded']+r['raw']for r in hist[5:]]==[183*x for x in (B,A-B,2*A)],'held frame')
    save(dest/'u37-probes.tsv',hist)
    save(dest/'u37-distance.tsv',bins)
    print('tested',sum(r['raw']for r in hist[5:]),'held',
          sum(r['repaired_novel'] for r in hist[5:]),'novel misses',flush=True)


if __name__=='__main__':
    report(*map(Path,sys.argv[1:]))
