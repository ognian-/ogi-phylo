"""Independent deletion-contraction replay and moment checks for A21 d6."""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from math import comb
from pathlib import Path
from a21_marked import ROOT, SITES, cases, check, f, pinned, read


def supports(edges,nested):
    """Unweighted size diagnostic, before imposing explicit banned clades."""
    masks = tuple(edges)
    graph = [sum(1<<j for j,y in enumerate(masks)
                 if i!=j and (not x&y or (nested and x&y in (x,y))))
             for i,x in enumerate(masks)]

    @cache
    def count(active):
        if not active:
            return 1
        i = min((i for i in range(len(graph)) if active>>i&1),
                key=lambda j: (active&graph[j]).bit_count())
        return count(active^(1<<i))+count(active&graph[i])

    return count((1<<len(graph))-1)


@cache
def binary(a,b):
    if min(a,b)==0:
        return ((1 if a else 2 if b else 3, 0, f(a+b)),)
    out = Counter()
    for i in range(a+1):
        for j in range(b+1):
            if not (0 < i+j < a+b):
                continue
            factor = comb(a,i)*comb(b,j)
            for x,u,left in binary(i,j):
                for y,v,right in binary(a-i,b-j):
                    cost = u+v+int(not x&y)
                    if cost<=4:
                        out[x&y or x|y,cost] += factor*left*right
    check(all(count%2==0 for count in out.values()), 'nonintegral orientation')
    return tuple((mask,d,count//2) for (mask,d),count in sorted(out.items()))


def flat(root,base,edges,masks,banned):
    red=sum(1<<j for j,x in enumerate(masks) if x==1)
    blue=sum(1<<j for j,x in enumerate(masks) if x==2)
    marks=sorted(set(edges)|set(banned),key=lambda x:(x.bit_count(),x))
    meets=[sum(1<<j for j,t in enumerate(marks) if t&x) for x in marks]

    def include(x):
        return sum(1<<j for j,t in enumerate(marks) if t!=x and t&x==t)

    @cache
    def families(active):
        # Delete the largest candidate or contract it and delete all
        # intersecting candidates. Keep deltas to the direct tip counts.
        if not active:return ((0,0,0,0,1),)
        i=active.bit_length()-1
        included=contribution(marks[i])
        answer=Counter({(a,b,n,c):v for a,b,n,c,v in families(active^(1<<i))})
        for a,b,n,c,v in families(active&~meets[i]):
            for x,y,m,d,u in included:
                if c+d<=4:answer[a+x,b+y,n+m,c+d]+=u*v
        return tuple((*p,t) for p,t in answer.items() if t)

    @cache
    def contribution(side):
        a,b,n=(side&red).bit_count(),(side&blue).bit_count(),side.bit_count()
        terms=Counter()
        for u,v,g,c,t in families(include(side)):
            x,y=a+u,b+v
            mult=t*(f(n+g)//f(x+y))
            for z,d,k in binary(x,y):
                if c+d<=4:terms[z,d+c]+=k*mult
        if side==root:return terms
        fac=-1 if side in banned else base**edges[side]-1
        return tuple(((z==1)-a,(z==2)-b,1-n,c,t*fac) for (z,c),t in terms.items() if t)

    out = contribution(root)
    families.cache_clear()
    contribution.cache_clear()
    return out


def second(parts,edges,masks,banned,want):
    inner,root=sorted(parts)
    base=f(root.bit_count())+1
    check(all(0<=v<base for v in want.values()), "invalid replay digits")
    inside=[i for i in range(len(masks)-1) if inner>>i&1]
    outside=[i for i in range(len(masks)-1) if not inner>>i&1]
    def lift(x,ports):
        return sum(1<<j for j,i in enumerate(ports) if x>>i&1)

    def split(rows):
        lo,hi={},{}
        for side,weight in rows.items():
            if side&inner==side:
                lo[lift(side,inside)]=weight
            else:
                check(side&inner in (0,inner),'crossing edge')
                hi[(lift(side,outside)<<1)+bool(side&inner)]=weight
        return lo,hi

    e1,e2=split(edges)
    b1,b2=split(dict.fromkeys(banned))
    lower=flat((1<<len(inside))-1,base,e1,tuple(masks[i] for i in inside),b1)
    out=Counter()
    for x in {x for x,c in lower}:
        upper=flat((2<<len(outside))-1,base,e2,(x,)+tuple(masks[i] for i in outside),b2)
        for (z,d),count in upper.items():
            value=d+int(not z&masks[-1])
            for (u,c),t in lower.items():
                if u==x and c+value<=4:out[value+c]+=count*t
    for d in range(5):
        expected=sum(v*base**w for (cost,w),v in want.items() if cost==d)
        check(out[d]==expected,'wrong projected score or mark histogram')

def records(path,b,c,n):
    out = {}
    seen = set()
    for r in read(path,f'rows-{b}-{c}.tsv'):
        j,site,t = map(int,(r['ban'],r['site'],r['score']))
        check((j,site,t) not in seen,'duplicate score')
        seen.add((j,site,t))
        v = list(map(int,r['histogram'].split(',')))
        check(len(v)==n and min(v)>=0,'wrong degree or signs')
        out.setdefault((j,site),Counter()).update({(t,w):x for w,x in enumerate(v)})
    check(seen=={(j,i,t) for j in (0,1) for i in (0,*SITES) for t in range(5 if i else 1)},
          'wrong menu')
    return out


def moments(r,data):
    hist = list(map(int,r['histogram'].split(',')))
    check(hist==[data[0,0][0,w] for w in range(len(hist))], 'changed A20 mass')
    raw = {}
    for item in r['mixed_events'].split(','):
        i,t,*v = map(int,item.split('/'))
        raw[i,t] = v
    for item in r['fourth_events'].split(','):
        i,*v = map(int,item.split('/'))
        raw[i,2] += [v[2],v[10]]
    checks = 0
    for i in SITES:
        for t in (2,3,4):
            expected = raw[i,t]
            check(len(expected)>=3, 'missing reference moment')
            for k,value in enumerate(expected):
                total = sum(v*comb(w,k) for (score,w),v in data[0,i].items() if score<=t)
                check(total==value, ('moment mismatch',i,t,k))
                checks += 1
        for w in range(len(hist)):
            a = sum(data[0,i][d,w] for d in range(5))
            b = sum(data[1,i][d,w] for d in range(5))
            check(0<=hist[w]-a and 0<=data[1,0][0,w]-b<=hist[w]-a, 'invalid complement')
            check(all(data[0,i][d,w]>=data[1,i][d,w] for d in range(5)), 'invalid exclusion')
    return checks


def audit(source,archive):
    base = pinned(archive)
    prior = {(int(r['box']),int(r['class'])):r for r in read(base,'exact-marks.tsv')}
    names = []
    checked = 0
    for b,c,name,parts,edges,bans,queries in cases(archive,base):
        names.append((b,c,*name))
        raw = records(source,*name,int(prior[b,c]['degree'])+1)
        checked += moments(prior[b,c],raw)
        if name!=(b,c):
            continue
        if name==(125,9):
            check((supports(edges,True),supports(edges,False))==(312006080,489053),
                  'changed support counts')
        for legal in (0,1):
            for i,vector in [(0,(1,)*(max(parts).bit_length()+1)),*queries.items()]:
                second(parts,edges,vector,bans if legal else (),raw[legal,i])
        print('independently reconstructed', b,c,flush=True)
    check(len(names)==12 and names==[tuple(map(int,x.values())) for x in read(source,'menus.tsv')],
          'wrong source menus')
    print('matched reference moments',checked,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    audit(a.source,a.data)
