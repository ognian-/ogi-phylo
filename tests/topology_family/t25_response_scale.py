"""Decompose full / sampled counts over independent interior/exterior cuts."""
from collections import Counter,defaultdict
from dataclasses import dataclass
from fractions import Fraction
from math import prod
from pathlib import Path
import sys

from a15_founder import check, parse, table
from a15_founder_native import read
from t18_policy import CAP
from t19_replan import literal_tree,merged
from t25_response_acquire import Physical,load,writepins
from t25_response_transfer import POP,donors


@dataclass
class Winning:
    price: int
    count: int
    mass: dict
    profiles: dict
    arcs: tuple


def chart(e,active):
    """Retain all winning arcs. Outside counts give exact occurrence totals."""
    dp={m:{v.profile:[0,1,[]]} for m,v in e.tips.items()}
    cost=0
    for m,(a,b) in sorted(active):
        bucket=dp.setdefault(m,{})
        cost+=len(dp[a])*len(dp[b])
        check(cost<=CAP,'chart budget')
        for x,(p,n,_) in dp[a].items():
            for y,(q,k,_) in dp[b].items():
                z,d=e.fitch.join(x,y)
                val=p+q+d
                if z not in bucket or val<bucket[z][0]: bucket[z]=[val,0,[]]
                if val==bucket[z][0]:
                    bucket[z][1]+=n*k
                    bucket[z][2].append((a,x,b,y))
    roots=[(v+e.fitch.join(z,e.fitch.leaves[0])[1],z,c)
           for z,(v,c,_) in dp[e.full].items()]
    best=min(v for v,z,c in roots)
    total=sum(c for v,z,c in roots if v==best)
    outside=Counter((e.full,z) for v,z,c in roots if v==best)
    arcs=[]
    mass={}
    visits={}
    fixed={}
    for m in sorted(dp,reverse=True):
        hits=0
        live=[]
        for z,(_,c,edges) in dp[m].items():
            factor=outside[m,z]
            if not factor: continue
            hits+=factor*c
            live.append(z)
            for a,x,b,y in edges:
                outside[a,x]+=factor*dp[b][y][1]
                outside[b,y]+=factor*dp[a][x][1]
                arcs.append((m,z,a,x,b,y))
        check(hits<=total,'nonbinary visit')
        visits[m]=hits
        if hits==total and len(live)==1 and m not in e.tips:
            fixed[m]=live[0]
            mass[m]=dp[m][live[0]][1]
    # Orient the parent side of each grammar split towards a child.
    # Parent context and sibling have disjoint observations, including
    # the observed reference on precisely the parent side.
    ext={e.full:{e.fitch.leaves[0]:(0,1)}}
    for m,(a,b) in sorted(active,reverse=True):
        for c,s in ((a,b),(b,a)):
            dest=ext.setdefault(c,{})
            cost+=len(ext[m])*len(dp[s])
            check(cost<=100000,'reverse chart cap')
            for x,(v,n) in ext[m].items():
                for y,(q,k,_) in dp[s].items():
                    z,d=e.fitch.join(x,y)
                    price=v+q+d
                    old=dest.get(z)
                    if old is None or old[0]>price: dest[z]=(price,n*k)
                    elif old[0]==price: dest[z]=(price,n*k+old[1])
    for m in sorted(dp,reverse=True):
        if m in e.tips or m==e.full: continue
        cost+=len(dp[m])*len(ext[m])
        check(cost<=100000,'profile pairing cap')
        left=set()
        right=set()
        both=0
        for x,(v,n,_) in dp[m].items():
            for y,(q,k) in ext[m].items():
                _,d=e.fitch.join(x,y)
                check(v+q+d>=best,'invalid exterior price')
                if v+q+d==best:
                    left.add(x)
                    right.add(y)
                    both+=n*k
        check(both==visits[m],'bad inside/outside count')
        if both!=total: continue
        lsum=sum(dp[m][x][1] for x in left)
        rsum=sum(ext[m][y][1] for y in right)
        # Distinct named winners inject into pairs of projected trees.
        # Full cardinality proves independence, even with multiple profiles.
        check(lsum*rsum>=total,'lost projection')
        if m in fixed:
            check(lsum*rsum==total and mass[m]==lsum,'fixed profile did not separate')
        if lsum*rsum==total:
            mass[m]=lsum
    mass[e.full]=total
    return Winning(best,total,mass,fixed,tuple(arcs))


def blocks(e,trees,cuts,parents):
    """Between successive cuts, every outlet is used once per realization."""
    owner={e.full:e.full}
    arcs=defaultdict(set)
    divisor=Counter()
    for m,q in parents.items(): divisor[q]=(divisor[q] or 1)*trees.mass[m]
    for edge in trees.arcs:
        m,z,a,x,b,y=edge
        upper=owner[m]
        arcs[upper].add(edge)
        for below in (a,b):
            if below in cuts:
                check(parents[below]==upper,'unexpected outlet')
                owner[below]=below
                continue
            check(owner.setdefault(below,upper)==upper,'crossing blocks')
    size={}
    for m in cuts:
        k,rem=divmod(trees.mass[m],divisor[m] or 1)
        check(k>=1 and rem==0 and arcs[m],'unfactored block')
        size[m]=k
    check(prod(size.values())==trees.count,'incomplete product')
    return size,arcs


def decompose(e,charts,mode,g,cuts,records,factors):
    parents={m:min(c for c in cuts if m!=c and m&c==m) for m in cuts if m!=e.full}
    data=defaultdict(list)
    count=[]
    for tiny,large in charts:
        check(tiny.price==large.price,'different optimum')
        s,u=blocks(e,tiny,cuts,parents)
        f,v=blocks(e,large,cuts,parents)
        for m in cuts:
            check(u[m]<=v[m] and s[m]<=f[m],'inconsistent support')
            data[m].append((s[m],f[m],frozenset(u[m]),frozenset(v[m])))
        count.append(Fraction(large.count,tiny.count))
        check(count[-1]==prod(Fraction(f[m],s[m]) for m in cuts),'mismatched scale')
    ratios=Counter()
    for m in sorted(cuts):
        z=data[m]
        shape=[(a,b) for _,_,a,b in z]
        r=[Fraction(f,s) for s,f,_,_ in z]
        if all(x==1 for x in r): continue
        ratios['active']+=1
        ratios['same']+=len(set(shape))==1
        ratios['post']+=len(set(shape[1:]))==1
        ratios['ratio']+=len(set(r))>1
        ratios['varies']+=len(set(r[1:]))>1
        child=sum(p==m for p in parents.values())
        factors.append([mode,g,format(m,'x'),m.bit_count(),child,int(m==e.full),
                     len(set(shape)),len(set(shape[1:])),r[0],','.join(map(str,sorted(set(r[1:])))),
                     z[0][0],z[0][1],','.join(f'{a}/{b}' for a,b in sorted({v[:2] for v in z[1:]}))])
    records.append([mode,g,len(cuts),*[ratios[k] for k in ('active','same','post','ratio','varies')],
                    count[0],','.join(map(str,sorted(set(count[1:])))),
                    sum(x==count[0] for x in count[1:])])


def scale(root,path,save):
    e=Physical(root,'d10')
    factors=[]
    records=[]
    for g,(panel,i) in enumerate(POP):
        folder=path/'held'/f'{panel}-{i}'
        _,peers=load(e,folder)
        small=merged(peers)
        full=merged(donors(e,path,g))
        check(small<=full,'receiver order')
        charts=[(chart(e,small),chart(e,full))]
        a=read(folder/'outcomes.tsv')
        b=read(folder/'expanded.tsv')
        for j,(r,q) in enumerate(zip(a,b,strict=True)):
            if j%2==0: more=frozenset()
            more=more|literal_tree(e.read(parse(r['clades'])))
            pair=chart(e,small|more),chart(e,full|more)
            for t,row in zip(pair,(r,q),strict=True):
                check((t.price,t.count)==(int(row['recipient']),int(row['volume'])),
                      'donor count mismatch')
            charts.append(pair)
        # Keep a uniform interface, including its whole Fitch profile,
        # simultaneously over both receivers and all thirteen times.
        cuts={m for m,x in charts[0][0].profiles.items()
              if all(t.profiles.get(m)==x for pair in charts for t in pair)}
        cuts.add(e.full)
        common=set.intersection(*(set(t.mass) for pair in charts for t in pair))
        check(cuts<=common,'lost fixed cut')
        for mode,partition in (('profile',cuts),('product',common)):
            decompose(e,charts,mode,g,partition,records,factors)
    table(save/'scale.tsv','mode group cuts factors static post_static changes post_changes '
          'opening post retained',records)
    table(save/'factors.tsv','mode group root tips outlets global shapes post_shapes opening_ratio '
          'post_ratios six_open full_open post_six_full',factors)
    (save/'scale.sha256').write_text(writepins(save,['scale.tsv','factors.tsv']))


if __name__=='__main__':
    root,parent=(Path(s).resolve() for s in sys.argv[1:3])
    scale(root,parent/'transfer',parent)
