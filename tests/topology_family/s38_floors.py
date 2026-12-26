"""Does optimizing the number of tight binary floors preserve a minimizer?

For up to four variable coordinates, solve every possible terminal set in
the binary cube. Compare with named rooted trees, keeping even the ties.
"""
from collections import Counter
from itertools import combinations_with_replacement, permutations
from pathlib import Path
import sys
import subprocess as sp
from math import comb, prod
from hashlib import sha256
from optimal import trees, clades, brute, check
from t29_live_open import save


def bits(x):
    while x:
        b=x&-x
        yield b.bit_length()-1
        x^=b


def components(w,edges):
    count=0
    while w:
        count+=1
        pending=w&-w
        w^=pending
        while pending:
            b=pending&-pending
            extension=edges[b.bit_length()-1]&w
            pending=(pending^b)|extension
            w^=extension
    return count


def laminar(columns):
    best=0
    for j in range(1,1<<len(columns)):
        if j.bit_count()<=best:
            continue
        masks=[columns[t]for t in bits(j)]
        if all(not (x&y and x&~y and y&~x)for x in masks for y in masks):
            best=j.bit_count()
    return best


def canonical(w,k):
    return min(sum(1<<sum(1<<perm[j]for j in bits(x))for x in bits(w))
               for perm in permutations(range(k)))


def cube(k,summary,orbits):
    # Word zero is the mandatory reference. A terminal selection u gives
    # the vertex set w=1+2*u. Distinct leaf names are restored separately.
    width=1<<k
    count=1<<(width-1)
    sides=[sum(1<<x for x in range(width)if x>>i&1)for i in range(k)]
    outside=[[sum(1<<(x^1<<i)for i in bits((width-1)^j))for x in range(width)]
             for j in range(width)]
    candidates=[j for j in range(width-1,0,-1)]
    candidates.sort(key=int.bit_count,reverse=True)
    costs=[bytearray([255])*count for _ in range(k+1)]
    active=[]
    for u in range(count):
        w=1+2*u
        if not all(w&s for s in sides):
            continue
        active.append(u)
        if components(w,outside[0])!=1:
            continue
        # A tree spanning w can use every selected direction only once
        # iff contracting all remaining edges gives |J|+1 components.
        cap=next((j.bit_count()for j in candidates
                  if components(w,outside[j])==j.bit_count()+1),0)
        for i in range(cap+1):
            costs[i][u]=u.bit_count()
    # Minimize over all connected supersets, retaining the number of
    # directions required to change just once.
    for u in reversed(active):
        for j in bits((count-1)^u):
            v=u|1<<j
            for row in costs:
                if row[v]<row[u]:
                    row[u]=row[v]
    outcomes={}
    by_size=Counter()
    for u in active:
        w=1+2*u
        wanted=laminar([w&s for s in sides])
        price=costs[0][u]
        held=costs[wanted][u]
        kept=max(i for i,row in enumerate(costs)if row[u]==price)
        check(u.bit_count()<=price<=held<width and 1<=wanted<=k and
              kept<=wanted and all(row[u]==255 for row in costs[wanted+1:]),
              'cube price or independent laminarity')
        by_size[w.bit_count(),wanted,kept,held-price]+=1
        outcomes[w]=wanted,price,held,kept
        if held>price:
            orbits[k,canonical(w,k)]+=1
    for (size,wanted,kept,gap),num in sorted(by_size.items()):
        summary.append(dict(columns=k,words=size,display=wanted,at_optimum=kept,
                            excess=gap,supports=num))
    check(sum(by_size.values())==len(active),'lost words')
    return outcomes


def fitch(t,c):
    if isinstance(t,int):
        return 1<<((c>>t)&1),0
    a,u=fitch(t[0],c)
    b,v=fitch(t[1],c)
    return a&b or a|b,u+v+int(not a&b)


def column(t,c):
    a,d=fitch(t,c)
    return d+int(not a&1)


def literal(k,outcomes,history,examples):
    names=trees(5)
    keys=[clades(t)[1]for t in names]
    check(len(set(keys))==len(names)==105,'named trees')
    masks=[x for x in range(1,31)if x.bit_count()>1]
    profiles={x:[column(t,x)for t in names]for x in masks}
    for x,a in profiles.items():
        check(all((p==1)==(x in tree)for tree,p in zip(keys,a,strict=True)),'floor')
    groups={'distinct':Counter(),'multiset':Counter()}
    seen=set()
    for cs in combinations_with_replacement(masks,k):
        words=[sum(1<<j for j,c in enumerate(cs)if c>>i&1)for i in range(5)]
        w=1|sum(1<<x for x in set(words))
        prices=list(zip(*(profiles[c]for c in cs),strict=True))
        totals=list(map(sum,prices))
        hits=[q.count(1)for q in prices]
        top=max(hits)
        best=min(totals)
        held=min(p for p,h in zip(totals,hits)if h==top)
        kept=max(h for p,h in zip(totals,hits)if p==best)
        check(outcomes[w]==(top,best,held,kept),'named and projected optimum disagree')
        winners=totals.count(best)
        survivors=sum(1 for p,h in zip(totals,hits)if p==best and h==top)
        partial=0<survivors<winners
        strict=held>best
        check(strict==(survivors==0),'winner count')
        for label,z in groups.items():
            if label=='distinct'and len(set(cs))<k:
                continue
            z.update(cases=1,partial=int(partial),strict=int(strict),winners=winners,
                     retained=survivors)
        if len(set(cs))<k or not (strict or partial) or strict in seen:
            continue
        seen.add(strict)
        rows=[''.join('C'if c>>i&1 else 'A'for c in cs)for i in range(5)]
        audit={}
        p,answer=brute('A'*k,rows,audit)
        check(p==best and len(answer)==winners and
              all(audit[q]==r for q,r in zip(keys,totals,strict=True)),'Sankoff')
        for i,(p,h)in enumerate(zip(totals,hits,strict=True)):
            if p==best or (p==held and h==top):
                examples.append(dict(columns=k,strict=int(strict),masks=','.join(map(str,cs)),
                    tips=','.join(rows),display=top,best=best,held=held,family=winners,
                    retained=survivors,rank=i,clades=','.join(map(str,keys[i])),
                    prices=','.join(map(str,prices[i])),total=p,shown=h))
    for label,z in groups.items():
        history.append(dict(columns=k,policy=label,**z))


def volumes(columns,full):
    # For each choice of required columns count every named refinement.
    # Duplicated columns are distinct questions on the same clade.
    result=Counter()
    for j in range(1<<len(columns)):
        nodes={full}|{columns[i]for i in bits(j)}
        if any(a&b and a&~b and b&~a for a in nodes for b in nodes):
            continue
        degree={x:x.bit_count()for x in nodes}
        for v in nodes-{full}:
            up=min((x for x in nodes if x!=v and v&x==v),key=int.bit_count)
            degree[up]-=v.bit_count()-1
        result[j.bit_count()]+=prod(prod(range(3,2*d-2,2))for d in degree.values())
    return result


def census(dest,tool,book,orbit_rows):
    response=sp.run([tool,'atlas'],text=True,stdout=sp.PIPE,check=True)
    lines=response.stdout.splitlines()
    zero,solved,reused,work,states=map(int,lines.pop().split())
    check(not zero and solved+reused==(1<<15)-1 and work>states>solved,'atlas work')
    direct=sp.run([tool],input=''.join(str(r['canonical'])+'\n' for r in orbit_rows),
                  text=True,stdout=sp.PIPE,check=True)
    physical={}
    for line in direct.stdout.splitlines():
        w,n,h,volume,price,count,joins=map(int,line.split())
        check((w,h)not in physical and n==w.bit_count()-1 and joins,'direct duplicate')
        physical[w,h]=(volume,price,count,joins)
    strict={r['canonical']for r in orbit_rows}
    totals={}
    explicit=[]
    seen=set()
    smallest=[]
    for line in lines:
        k,w,*values=map(int,line.split())
        n=w.bit_count()-1
        check((k,w)in book and (k,w)not in seen and len(values)==15,'atlas support')
        seen.add((k,w))
        best,price,held,kept=book[k,w]
        bins=[tuple(values[3*i:3*i+3])for i in range(5)]
        for h,(v,p,c)in enumerate(bins):
            check((0<c<=v and k<=p<99 and h<=k)or(v,p,c)==(0,99,0),'invalid bin')
            if w in strict and v:
                size,minimum,number,joins=physical.pop((w,h))
                check((v,p,c)==(size,minimum,number),'different root profile')
                explicit.append(dict(canonical=w,tips=n,shown=h,trees=v,price=p,winners=c,
                                     chart_joins=joins))
        check(max(i for i,(v,p,c)in enumerate(bins)if v)==best and
              min(p for v,p,c in bins)==price and bins[best][1]==held and
              max(i for i,(v,p,c)in enumerate(bins)if price==p)==kept,'cube discrepancy')
        masks=[sum(1<<x for x in bits(w)if x>>j&1)for j in range(k)]
        moments=volumes(masks,w-1)
        for j in range(k+1):
            check(sum(comb(h,j)*v for h,(v,p,c)in enumerate(bins))==moments[j],
                  'incorrect display census')
        optimal=sum(c for v,p,c in bins if p==price)
        survivors=bins[best][2]if price==held else 0
        if n<=5 and survivors<optimal:
            smallest.append((n,k,optimal,survivors))
        t=totals.setdefault((k,n),Counter())
        t.update(supports=1,partial=int(0<survivors<optimal),strict=int(not survivors),
                 winners=optimal,retained=survivors,two=int(held-price==2))
    check(not physical and len(seen)==len(book) and min(smallest)[:2]==(5,3),
          'incomplete named census')
    save(dest/'s38-floor-physical.tsv',explicit)
    save(dest/'s38-floor-names.tsv',[dict(columns=k,tips=n,**z)
         for (k,n),z in sorted(totals.items())])
    save(dest/'s38-floor-work.tsv',[dict(solved=solved,translated=reused,products=work,
         states=states,inputs=len(seen),sha256=sha256(response.stdout.encode()).hexdigest())])


def run(dest,tool):
    book={}
    history=[]
    summary=[]
    cases=[]
    orbits=Counter()
    orbit_rows=[]
    for k in range(1,5):
        prices=cube(k,summary,orbits)
        book.update({(k,w):v for w,v in prices.items()})
        literal(k,prices,history,cases)
        for (m,w),count in sorted(orbits.items()):
            if k!=m:
                continue
            wanted,p,q,kept=prices[w]
            orbit_rows.append(dict(columns=k,canonical=w,words=','.join(map(str,bits(w))),
                display=wanted,at_optimum=kept,price=p,held=q,excess=q-p,supports=count))
    check(min(r['columns']for r in summary if r['excess'])==4 and
          min(r['words']for r in summary if r['excess'])==6 and
          min(r['columns']for r in history if r['partial'])==3,'changed obstruction')
    check(sum(r['supports']for r in summary if r['excess'])==sum(orbits.values()),
          'lost strict case')
    census(dest,tool,book,orbit_rows)
    for name,rows in [('cube',summary),('literal',history),('witness',cases),('orbits',orbit_rows)]:
        save(dest/f's38-floor-{name}.tsv',rows)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
