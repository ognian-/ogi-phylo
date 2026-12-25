"""Enumerate all word insertions on the nine old contradictions.

This is an independent graph construction. Lower-dimensional projections,
weighted pairs of cuts and actual point midpoints are different claims.
"""
from collections import Counter
from functools import lru_cache
from itertools import product,combinations
from pathlib import Path
import sys
from optimal import check as must
from a31_frontier import model
from a36_words import text,historical
from t29_live_open import save

def components(W, C):
    unseen = set(W)
    r = 0
    while unseen:
        r += 1
        stack = [unseen.pop()]
        while stack:
            x = stack.pop()
            attach = {y for y in unseen if sum(1 << i for i,(a,b) in enumerate(zip(x,y)) if a!=b).bit_count()==1
                      and all(a==b for i,(a,b) in enumerate(zip(x,y)) if C>>i & 1)}
            unseen.difference_update(attach)
            stack.extend(attach)
    return r

def subset(x,C):
    return tuple(a for i,a in enumerate(x) if C>>i&1)

def words(W):
    """None is the option of using no new word. Others must save for at least one cut."""
    allW = set(W)
    touch = {}
    for i,alphabet in enumerate(zip(*W)):
        for y in W:
            for v in set(alphabet):
                z = y[:i]+(v,)+y[i+1:]
                if z not in allW:
                    touch.setdefault(z,set()).add(i)
    return [None]+[z for z,T in sorted(touch.items()) if len(T)>=2]

def graph(W,x):
    return W if x is None else W+[x]

def cut(W,c,C,X):
    r = components(W,C)
    d = len({subset(y,C) for y in W})
    paid = sum(subset(c,C))
    saving = tuple(r-components(graph(W,z),C) for z in X)
    s = sum(c)-len(W)+1
    alpha2 = min(2*(r-d),2*(len(c)-C.bit_count()-1),max(r-d,2*max(saving)))
    return r,d,r-1-paid,saving,2*(r-1-paid)<=s*alpha2

def example():
    W = [tuple(map(int,y)) for y in ('0000','0001','1101','1001','0111','1110','1100','0101')]
    c = (3,2,1,2)
    assert c[2]+c[2]+c[3]+sum(c)==12
    n = 0
    for A in range(1,16):
        V = sorted({subset(y,A) for y in W})
        p = subset(c,A)
        assert sum(p)>=len(V)-1
        X = words(V)
        Y = [None]+[z for z in product(range(2),repeat=len(p)) if z not in V]
        for C in range((1<<len(p))-1):
            t = cut(V,p,C,X)
            u = cut(V,p,C,Y)
            assert max(t[3])==max(u[3]) and t[4] and u[4], (A,C,t,u)
            n += 1
        if sum(p)-len(V)+1==1:
            ok = [z for z in Y if all(sum(subset(p,C))>=components(graph(V,z),C)-1 for C in range(1<<len(p)))]
            assert bool(ok)==(A!=15)
    assert n==65
    print('7 tips, reference 0000, vector',c,'passes all',n,'A35 one-word tests')
    for Z in (X,Y):
        A,B = (cut(W,c,C,Z) for C in (4,12))
        assert A[:3]==(3,2,1) and B[:3]==(5,4,1)
        assert max(a+b for a,b in zip(A[3],B[3])) == 1
        assert A[0]+B[0]-A[1]-B[1] == 2
    # Named unordered binary topologies, Fitch masks at root, then charge reference.
    @lru_cache(None)
    def alltrees(bits):
        if bits.bit_count()==1:
            return [(tuple(1<<a for a in W[bits.bit_length()]),(0,)*4)]
        out = []
        u = (bits-1)&bits
        while u:
            if u&(bits&-bits):
                for (a,e),(b,f) in product(alltrees(u),alltrees(bits^u)):
                    out.append((tuple(x&y or x|y for x,y in zip(a,b)),
                                tuple(g+h+int(not x&y) for x,y,g,h in zip(a,b,e,f))))
            u = (u-1)&bits
        return out
    votes=Counter(tuple(p+int(not x&1) for p,x in zip(e,a)) for a,e in alltrees(127))
    assert sum(votes.values())==10395 and c not in votes
    dist = Counter()
    for y,m in votes.items():
        margin = 2*y[2]+y[3]+sum(y)-13
        assert margin>=0
        dist[margin]+=m
    print(sum(votes.values()),'trees',len(votes),'vectors',dist[0],'at equality, minimum margin',min(dist))

    must(dist[0]==220,'wrong equalities')
    return [dict(margin=k,named=n)for k,n in sorted(dist.items())]


def edges(W):
    for i,j in combinations(range(len(W)),2):
        neq=[a for a,(x,y) in enumerate(zip(W[i],W[j])) if x!=y]
        if len(neq)==1:
            yield i,j,neq[0]

def trees(W,requests):
    """Enumerate spanning trees subject to color budgets."""
    E=sorted(edges(W),key=lambda e:e[2])
    if len(E)<len(W)-1:return
    def search(i,labels,remain,T):
        if not any(remain):
            assert len(set(labels))==1 and len(T)==len(W)-1
            return T
        if len(E)-i<sum(remain):return
        for j in range(i,len(E)):
            a,b,k=E[j]
            u,v=labels[a],labels[b]
            if any(remain[:k]):return
            if u==v or remain[k]==0:continue
            R=list(remain)
            R[k]-=1
            r=search(j+1,[u if t==v else t for t in labels],R,T+[(a,b,k)])
            if r:return r
    for request in requests:
        ans=search(0,list(range(len(W))),request,[])
        if ans:
            yield request,ans

def check(W,request,T):
    seen={0}
    assert sorted(k for i,j,k in T)==[k for k,n in enumerate(request) for _ in range(n)]
    for i,j,k in T:
        assert [a for a,(x,y) in enumerate(zip(W[i],W[j])) if x!=y]==[k]
    for _ in W:
        for i,j,k in T:
            if i in seen or j in seen:seen.update((i,j))
    assert seen==set(range(len(W))) and len(W)==len(T)+1

def reprice(values, W, edges):
    children=[[] for _ in W]
    for i,j,_ in edges:
        children[i].append(j)
        children[j].append(i)
    root=W.index(values[0])
    assert len(values)==298 and all(x in (1,2,4,8) for v in values for x in v)
    def visit(i,parent):
        nodes=[k for k,y in enumerate(values[1:],1) if y==W[i]]
        nodes.extend(v for j in sorted(children[i]) if j!=parent and (v:=visit(j,i)) is not None)
        if not nodes:return None
        a,*rest=nodes
        for b in rest:a=(a,b)
        return a
    tree=visit(root,None)
    def price(v):
        if isinstance(v,int):
            return values[v], [0]*len(values[v]), [v]
        x,a,p=price(v[0])
        y,b,r=price(v[1])
        return ([(u&w) or (u|w) for u,w in zip(x,y)],
                [i+j+int(not(u&w)) for i,j,u,w in zip(a,b,x,y)],p+r)
    states,counts,labels=price(tree)
    assert sorted(labels)==list(range(1,298))
    return tuple(c+int(not (x&y)) for c,x,y in zip(counts,states,values[0]))

def finder(W,q,X,limits,values):
    req=[b for b in product(*(range(1,2*k) for k in q)) if sum(b)==len(W)-1 and all(
        sum(subset(b,C))>=m for C,m in limits.items())]
    choices={tuple(2*k-x for k,x in zip(q,b)):(b,t) for b,t in trees(W,req)}
    if not choices:return False
    for u,v in combinations(X,2):
        V=W+[u,v]
        if sum(1 for _ in edges(V))<len(V)-1:continue
        for a,t in trees(V,choices):
            b,T=choices[a]
            check(W,b,T)
            check(V,a,t)
            assert all(x+y==2*k for x,y,k in zip(b,a,q))
            low,high=reprice(values,W,T),reprice(values,V,t)
            assert all(i<=j for i,j in zip(low+high,b+a))
            if low!=b or high!=a:continue
            return [(0,low,(),T),(2,high,(u,v),t)]
    return False


def resolve(bank,g,c,trees_out):
    proper = []
    count = 0
    for A in range(1,63):
        h,p = subset(g,A),subset(c,A)
        W = sorted(set(bank.proof.values(h)))
        if sum(p)<len(W)-1:
            proper.append((len(h),h,-1))
            continue
        X = [None]+sorted(set(product(*(set(v) for v in zip(*W))))-set(W))
        for C in range((1<<len(h))-1):
            count += 1
            if not cut(W,p,C,X)[-1]:
                proper.append((len(h),h,C))
                break
    W = sorted(set(bank.proof.values(g)))
    must(len(W)==sum(c),'wrong slack')
    X = [None]+sorted(set(product(*(set(v) for v in zip(*W))))-set(W))
    constraints = {C:cut(W,c,C,X) for C in range(63)}
    must(all(r[4] and max(r[3])>=r[2] for r in constraints.values()),'individual failure')
    must(not any(all(v[3][j]>=v[2] for v in constraints.values())
                 for j in range(len(X))),'feasible word')
    priced = []
    for C,D in combinations(constraints,2):
        a,b = constraints[C],constraints[D]
        top = max(x+y for x,y in zip(a[3],b[3],strict=True))
        alpha = max(2*top,a[0]+b[0]-a[1]-b[1])
        if alpha<2*(a[2]+b[2]):
            priced.append((alpha,C,D,top))
    if proper:
        kind = 'smaller'
    elif priced:
        kind = 'weighted'
    else:
        kind = 'midpoint'
        limits = {C:components(W,C)-1 for C in range(64)}
        witness = finder(W,c,X[1:],limits,bank.proof.values(g))
        must(witness,'failed midpoint')
        for s,q,extra,T in witness:
            trees_out.append(dict(sites=text(g),cost=text(c),slack=s,vector=text(q),
                    extra='|'.join(map(text,extra)) or '-',edges='|'.join(map(text,T))))
    return dict(sites=text(g),cost=text(c),kind=kind,options=len(X),projections=62,
                tested=count,smaller=len(proper),first=text(min(proper)[1])if proper else'-',
                rows=len(priced),certificate=text(min(priced))if priced else'-')


def run(root,data,dest):
    must(__debug__,'control assertions must be enabled')
    dest.mkdir(exist_ok=True,parents=True)
    save(dest/'d10-seven.tsv',example())
    bank = model(data).b
    trees_out = []
    cases = [resolve(bank,g,c,trees_out) for g,c in historical(root,data,'check')]
    must(Counter(r['kind'] for r in cases)==dict(smaller=3,weighted=3,midpoint=3),'control split')
    save(dest/'d10-literal.tsv',cases)
    save(dest/'d10-midpoints.tsv',trees_out)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
