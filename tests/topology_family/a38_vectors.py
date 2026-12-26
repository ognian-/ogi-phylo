"""Test exact four-site change budgets, then apply them to paid d10 offers."""
from collections import Counter
from functools import cache
from itertools import combinations_with_replacement,permutations,product
from hashlib import sha256
from math import comb,gcd
from pathlib import Path
import subprocess as sp
import sys
from optimal import trees,check
from s38_floors import bits,column,cube
from t29_live_open import save
from u30_run import rows


def emit(raw,name,content,test):
    f=raw/f's38-sites-{name}.tsv'
    if test:
        check(rows(f)==[{k:str(v)for k,v in row.items()}for row in content],'changed '+name)
    else:
        save(f,content)


def fits(x,budget):
    return all(v<=p for v,p in zip(x,budget,strict=True))


@cache
def vector(n):
    return tuple((n>>j)&15 for j in (0,4,8,12))


def string(x):
    return ','.join(map(str,x))


@cache
def scores(n,mask):
    return tuple(column(t,mask)for t in trees(n))


def direct(w):
    names=list(bits(w-1))
    n=len(names)
    masks=[sum(1<<j for j,x in enumerate(names)if x>>i&1)for i in range(4)]
    return list(zip(*(scores(n,m)for m in masks),strict=True))


def literal(w,front,example):
    prices=direct(w)
    check(all(any(fits(x,v)for x in front)for v in prices)and set(front)<=set(prices),
          'different literal Pareto front')
    if not example:return []
    displays=[]
    for j in range(16):
        yes=[i for i in bits(j)]
        ok=[v for v in prices if all(v[i]<=example[i] for i in yes)]
        price=min(sum(v[i]for i in yes)for v in prices)
        check(bool(ok)==(j!=15) and price<=sum(example[i]for i in yes),'joint test')
        displays.append(dict(support=w,words=string(bits(w)),caps=string(example),sites=j,price=price,
                             names=len(prices),accepted=len(ok),witness=string(min(ok))if ok else '-'))
    return displays


SHAPES=[v for v in combinations_with_replacement(range(1,5),4)if gcd(*v)==1]


@cache
def orders(k):
    return sorted(set(permutations(SHAPES[k])))


def proved(front,weights):
    a,b,c,d=weights
    return min(a*x+b*y+c*z+d*t for x,y,z,t in front)


def certifies(budget,rates):
    a,b,c,d=budget
    return any(p*a+q*b+r*c+s*d<cost for (p,q,r,s),cost in rates)


def decode(tool):
    text=sp.run([tool,'fronts'],stdout=sp.PIPE,text=True,check=True).stdout
    for line in text.splitlines():
        w,fixed,scalar,exact,above,two,first,*data=map(int,line.split())
        start=2*(exact+above)
        failures=[(vector(data[j]),data[j+1])for j in range(0,start,2)]
        yield w,fixed,scalar,exact,above,two,first,list(map(vector,data[start:])),failures


def receipt(front,example):
    return sum(1<<j for j in range(len(SHAPES))
               if certifies(example,[(p,proved(front,p))for p in orders(j)]))


def cuts(out,hits):
    clauses=Counter(mask for w,front,example,mask in hits if mask)
    first=[]
    used=0
    witnesses=[]
    forbidden=set()
    directions=[]
    for mask in sorted(clauses,key=lambda m:(m.bit_count(),m)):
        if any(m&mask==m for m in first):continue
        check(not (mask&used),'lower-bound supports overlap')
        first.append(mask)
        used|=mask
        w,front,case,_=next(item for item in hits if item[-1]==mask)
        check(receipt(front,case)==mask,'different separation witness')
        # Permuting the columns transports both the cap and every solution.
        # Enumerate oriented witnesses without requiring a symmetric library.
        seen=set()
        actual=[p for j in bits(mask)for p in orders(j)
                if sum(a*b for a,b in zip(p,case,strict=True))<proved(front,p)]
        for order in permutations(range(4)):
            allowed=tuple(sorted(tuple(p[i]for i in order)for p in actual))
            if allowed in seen:continue
            seen.add(allowed)
            check(allowed and not forbidden.intersection(allowed),'not a disjoint lower certificate')
            forbidden.update(allowed)
            directions.append(dict(support=w,indices=string(order),caps=string(case[i]for i in order),
                                   alternatives='|'.join(map(string,allowed))))
        witnesses.append(dict(support=w,caps=string(case),occurrences=clauses[mask],
                              alternatives='|'.join(string(SHAPES[j])for j in bits(mask))))
    # The five disjoint clauses force at least five shapes. Check every
    # such choice against every other clause. Minimize oriented tests too.
    panels=[]
    for choice in product(*(bits(m)for m in first)):
        bits_used=sum(1<<i for i in choice)
        if all(mask&bits_used for mask in clauses):
            panels.append((sum(len(orders(i))for i in choice),tuple(sorted(choice))))
    panel=[]
    for amount,items in sorted(panels):
        panel.append(dict(orientations=amount,patterns='|'.join(string(SHAPES[i])for i in items)))
    weights=[x for k in min(panels)[1]for x in orders(k)]
    check(len(weights)==len(directions),'unresolved orientation count')
    applied=Counter()
    midpoints=[]
    last=None
    for w,front,case,mask in hits:
        if w!=last:
            rates={p:proved(front,p)for p in weights}
            last=w
        if not mask:
            x,y=next((x,y)for x in front for y in front if fits(tuple(a+b for a,b in zip(x,y,strict=True)),
                                                               tuple(2*v for v in case)))
            midpoints.append(dict(support=w,caps=string(case),left=string(x),right=string(y),
                                  equal=int(all(a+b==2*v for a,b,v in zip(x,y,case,strict=True)))))
            continue
        a,b,c,d=case
        price=next(p for p,rhs in rates.items()if p[0]*a+p[1]*b+p[2]*c+p[3]*d<rhs)
        applied[price]+=1
    emit(out,'required',witnesses,False)
    emit(out,'oriented',directions,False)
    emit(out,'panels',panel,False)
    emit(out,'tariff',[dict(weights=string(p),first=applied[p])for p in weights],False)
    emit(out,'midpoints',midpoints,False)


def catalogue(out,tool):
    bank=cube(4,[],Counter())
    hits=[]
    summary=Counter()
    by={}
    witnesses=[]
    obstructions=[]
    paired=[]
    for w,fixed,scalar,exact,above,two,first,front,failures in decode(tool):
        show,price,held,keep=bank.pop(w)
        check(sum(not m for v,m in failures)==two and sum(sum(v)==price for v,m in failures)==exact
              and len(set(v for v,m in failures))==len(failures),'conflict counts')
        for v,m in failures:
            check(not any(fits(x,v)for x in front)and sum(v)>=price,'unexpected admission')
            hits.append((w,front,v,m))
        one=[x.count(1)for x in front]
        costs=list(map(sum,front))
        check(front and max(one)==show and min(costs)==price and
              min(c for c,h in zip(costs,one,strict=True)if h==show)==held and
              max(h for c,h in zip(costs,one,strict=True)if c==price)==keep and
              len(front)==len(set(front))and all(min(x)>=1 and max(x)<=8 for x in front),
              'cube chart mismatch')
        check(0<=two<=exact+above and bool(first)==bool(exact+above),'cap census')
        size=w.bit_count()
        stat=by.setdefault(size,Counter())
        stat.update(supports=1,fixed=fixed,minimal=len(front),peak=0,scalar=scalar,at_price=exact,
                    over_price=above,midpoint=two,affected=int(bool(first)),literal=0,names=0)
        stat['peak']=max(stat['peak'],len(front))
        example=vector(first)if first else None
        if size<=6:
            witnesses+=literal(w,front,example)
            stat.update(literal=1,names=len(trees(size-1)))
        if example:
            check(not any(fits(x,example)for x in front)and sum(example)>=price,
                  'not an obstruction')
            key=(bool(exact),bool(above),bool(two))
            if summary[key]==0 or size<=6:
                obstructions.append(dict(support=w,words=string(bits(w)),price=price,held=held,
                                         caps=string(example),at_price=exact,over_price=above,midpoint=two,
                                         minimal=len(front)))
            summary[key]+=1
            if size<=6:
                prices=Counter(direct(w))
                for x in front:
                    y=tuple(2*a-b for a,b in zip(example,x,strict=True))
                    check(y in front and sum(x)==price and sum(y)==price,'missing opposite')
                    if x<y:paired.append(dict(support=w,first=string(x),second=string(y),midpoint=string(example),
                                              first_names=prices[x],second_names=prices[y]))
    check(not bank and witnesses and paired,'catalogue coverage')
    emit(out,'vectors',[dict(words=k,**v)for k,v in sorted(by.items())],False)
    emit(out,'holes',sorted(obstructions,key=lambda r:(len(r['words'].split(',')),r['support'])),False)
    emit(out,'restrictions',witnesses,False)
    emit(out,'opposites',paired,False)
    cuts(out,hits)


def offers(data,raw):
    from c38_sources import A35,A36,A37,PUB
    sources=['larch3-A30-B30.H0IyfLus','larch3-A31-B31.hrSfmI5A',
             'larch3-A32-B32.KvjqtxmH','larch3-A33-B33.E0k2xWC6',
             'larch3-A34-B34.5CDG4dw9',A35,A36,A37]
    for k,name in enumerate(sources,30):
        manifest='u30-receipts'if k==30 else 'd10-proof'if k<=35 else 'receipts'
        offset='unified'if k==30 else 'proof'if k<=35 else ''
        for line in (PUB/f'A{k}-B{k}/{manifest}.sha256').read_text().splitlines():
            pin,path=line.split()
            if Path(path).name!='offers.tsv':continue
            f=data/name/offset/path
            check(sha256(f.read_bytes()).hexdigest()==pin,'different archived offers')
            for r in rows(f):
                yield f'A{k}/{f.parent.name}'+('/'+r['arm']if 'arm'in r else ''),r
    for r in rows(raw/'proof/offers.tsv'):
        yield 'A38',r


def plans(data,raw,cols):
    from a19_repack_rows import Bank,parse_terms
    from independent import replay
    bank=Bank(data)
    for i,c in cols.items():
        bases=bank.proof.cols[i-1]
        check(c==''.join('01'[x!=bases[0]]for x in bases) and
              c==cols[bank.owner[i]] and bank.proof.floor[i]==1,'physical column')
    tree=replay.native(bank.proof.solution/'witness.pb')
    witness=Counter(i for *_,mut in tree.edges for i,v in mut)
    check(sum(witness.values())==replay.parse_tree(tree,literal=True)[3]==629,'literal control')
    yield 'control','witness',0,witness
    yield 'control','floors',0,{i:1 for i in cols}
    for cohort,r in offers(data,raw):
        paid=parse_terms(r['physical'])
        check(set(paid)<=bank.copies.keys() and min(paid.values())>0 and
              bank.base+sum(bank.copies[i]*v for i,v in paid.items())==628,'allocation')
        yield cohort,r['rank'],int(r['wave']),{i:1+paid.get(bank.owner[i],0)for i in cols}


def physical(rows_in,goals,cols,bins,raw,test,tool):
    cases=[]
    totals=Counter()
    labels='possible pair triple triple_vector price vector'.split()
    wanted={x[2]for x in rows_in}
    selected={w:front for w,_,_,_,_,_,_,front,_ in decode(tool)if w in wanted}
    prior=Counter()
    for k,s,w,*sites in rows_in:
        cohort,name,wave,x=goals[k]
        totals[k,s]+=1
        check(s in (4,5) and w==sum(1<<int(''.join(reversed(t)),2)
              for t in set(zip(*(cols[i]for i in sites),strict=True))),'foreign conflict')
        front=selected[w]
        budget=tuple(x[i]for i in sites)
        price=min(map(sum,front))
        check((sum(budget)<price)==(s==4) and not any(fits(q,budget) for q in front),
              'literal budget acceptance')
        rates=[(1,)*4]if s==4 else [q for i in sorted(bits(receipt(front,budget)),key=lambda i:(
            max(SHAPES[i]),sum(SHAPES[i]),i))for q in orders(i)]
        weights=next((q for q in rates if proved(front,q)>sum(a*b for a,b in zip(q,budget,strict=True))),())
        paid=sum(a*b for a,b in zip(weights,budget,strict=True))if weights else '-'
        best=proved(front,weights)if weights else '-'
        if not weights:
            check(any(all(a+b<=2*v for a,b,v in zip(x,y,budget,strict=True))
                      for x in front for y in front),'unpriced conflict')
        key=tuple(sites),weights,best
        cases.append(dict(cohort=cohort,rank=name,wave=wave,stage=labels[s],sites=string(sites),support=w,
                          budget=string(budget),price=price,weights=string(weights)or'-',paid=paid,
                          minimum=best,earlier=prior[key]))
        prior[key]+=1
    for k,b in enumerate(bins):
        if k>=2:
            check(all(b[labels[s]]==totals[k,s]for s in range(1,6)),'unreported case')
    emit(raw/'scores','paid-cuts',cases,test)


def paid(data,raw,tool,test):
    from a38_sites import alignment
    n,_,cols=alignment(data,raw/'scores','d10')
    goals=list(plans(data,raw,cols))
    check(len(set((g,k,w)for g,k,w,_ in goals))==len(goals)==150,'missing d10 offers')
    request=[f'{n+1} {len(cols)} {len(goals)}']+[f'{i} {c}'for i,c in cols.items()]
    for _,_,_,x in goals:
        request.append(' '.join(str(x[i])for i in cols))
    text=sp.run([tool,'paid'],input='\n'.join(request)+'\n',text=True,stdout=sp.PIPE,check=True).stdout
    bins=[{}for _ in goals]
    cases=[]
    stages='possible pair triple triple_vector price vector'.split()
    disputes=[]
    for line in text.splitlines():
        if line.startswith('failure'):
            disputes.append(list(map(int,line.split()[1:])))
            continue
        k,s,num,w,*sites=map(int,line.split())
        cohort,name,wave,x=goals[k]
        check(stages[s]not in bins[k],'duplicate response')
        bins[k][stages[s]]=num
        if num:
            rebuilt=1
            for z in zip(*(cols[i]for i in sites),strict=True):
                rebuilt|=1<<sum(int(q)<<i for i,q in enumerate(z))
            check(w==rebuilt and sorted(set(sites))==sites,'word mismatch')
            cases.append(dict(cohort=cohort,rank=name,wave=wave,stage=stages[s],sites=string(sites),support=w,
                              budget=string(x[i]for i in sites)))
    results=[]
    for (cohort,name,wave,_),seq in zip(goals,bins,strict=True):
        check(list(seq)==stages and sum(seq.values())==comb(len(cols),4),'missing physical selection')
        results.append(dict(cohort=cohort,rank=name,wave=wave,**seq))
    check(results[0]['possible']==comb(len(cols),4) and results[1]['pair']>0,'witness/floor controls')
    emit(raw/'scores','paid',results,test)
    emit(raw/'scores','paid-examples',cases,test)
    physical(disputes,goals,cols,bins,raw,test,tool)


if __name__=='__main__':
    mode=sys.argv[1]
    if mode=='catalogue':catalogue(Path(sys.argv[2]),sys.argv[3])
    else:
        check(mode in ('check','run'),'unknown mode')
        paid(Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4],mode=='check')
