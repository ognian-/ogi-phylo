"""Condition prices on the four physical charges of a d10 midpoint.

Only the representative binary sites are needed for the exclusions. A price
can leave a single site charge or the sum of two charges on the unknown side.
Check every projection with integers, including any upward rounding.
"""
from functools import cache
from itertools import combinations,product
from math import gcd
from types import SimpleNamespace
from optimal import check
from a19_repack_rows import terms,parse_terms
from a38_vectors import decode,proved,string
from u30_run import rows
from t29_live_open import save


def menus(count):
    # The last 4-count sites have the same positive weight. A zero
    # coefficient on a fixed site includes prices of proper restrictions.
    return [p+(q,)*(4-count)for q in range(1,5)
            for p in product(range(5),repeat=count)if gcd(q,*p)==1]


def install(bank,columns,tool):
    fronts={w:f for w,_,_,_,_,_,_,f,_ in decode(tool)}
    seen={i:int(v,2)for i,v in columns.items()if bank.owner[i]==i}
    all_tips=(1<<len(next(iter(columns.values()))))-1
    check(len(seen)==129 and all(columns[bank.owner[i]]==v for i,v in columns.items()),'address mismatch')
    weights={k:menus(k)for k in (2,3)}

    def cells(keys):
        out=[all_tips]
        for j in keys:
            v=seen[j]
            out=[m&(all_tips^v)for m in out]+[m&v for m in out]
        return out
    free={k:{s:cells(s)for s in combinations(seen,k)}for k in (1,2)}

    @cache
    def best(w,f):
        # The strongest remaining price in the menu. The equal-weight
        # comparison uses only unit prices on subsets, before rounding.
        k=len(f)
        front=fronts[w]
        if any(all(v<=b for v,b in zip(x,f)) and max(x[k:])==1 for x in front):
            return None,None
        unit=winner=None
        for p in weights[k]:
            # Apply the fixed costs and subtract the free sites' floors.
            q=p[-1]
            rhs=proved(front,p)
            r=rhs-sum(a*b for a,b in zip(f,p))-q*(4-k)
            if r<=0:continue
            if max(p)==1 and (not unit or r>unit[0]):
                unit=r,q,p,rhs
            if not winner or r*winner[1]>winner[0]*q:
                winner=r,q,p,rhs
        return unit,winner

    def choose(key,count):
        fixed=dict(key)
        limits=[{},{}]
        for picked in combinations(key,count):
            sites=tuple(i for i,v in picked)
            caps=tuple(v+1 for i,v in picked)
            left=cells(sites)
            for cols,right in free[4-count].items():
                if any(i in fixed for i in cols):continue
                w=sum(1<<(i+len(left)*j)for j,b in enumerate(right)for i,a in enumerate(left)if a&b)
                for out,result in zip(limits,best(w,caps),strict=True):
                    if not result:continue
                    r,q,p,rhs=result
                    if cols not in out or r*out[cols][1]>out[cols][0]*q:
                        out[cols]=r,q,p,rhs,sites,w
        return limits

    def proposals(key):
        unit,weighted=choose(key,3)
        yield 'unit',unit,False
        yield 'linear',weighted,False
        yield 'integer',weighted,True
        bounds={cols[0]:(v[0]+v[1]-1)//v[1]for cols,v in weighted.items()}
        _,pairs=choose(key,2)
        for cols,v in pairs.items():
            previous=sum(bounds.get(i,0)for i in cols)
            # If both leaves are at their floors, an incompatible pair
            # already forces at least one excess change.
            previous=max(previous,int(all(free[2][cols])))
            if v[0]>previous*v[1]:
                weighted[cols]=v
        yield 'pairs',weighted,True

    def derive(key,spec,rounded):
        extra=[]
        metadata=[]
        for cols,(r,q,p,rhs,sites,w)in sorted(spec.items()):
            # Reconstruct the entire physical word set independently
            # from the compact cell intersections used for discovery.
            physical=sites+cols
            support=sum(1<<int(''.join(reversed(t)),2)
                        for t in set(zip(*(columns[i]for i in physical),strict=True)))
            f=tuple(1+dict(key)[i]for i in sites)
            check(support==w and len(set(physical))==4 and not set(cols)&dict(key).keys()
                  and all(a>=0 for a in p)and p[len(f):]==(q,)*len(cols) and q>0
                  and proved(fronts[w],p)==rhs==r+sum(a*b for a,b in zip(f,p))+len(cols)*q,
                  'unverified price')
            b,d=((r+q-1)//q,1)if rounded else (r,q)
            extra.append((tuple((i,d)for i in cols),b))
            metadata.append(dict(sites=string(physical),support=w,weights=string(p),minimum=rhs,
                                 free=string(cols),numerator=r,denominator=q,required=b,coefficient=d))
        return extra,metadata
    return proposals,derive


def run(bank,columns,tool,keys,raw,mode,generate,verify,publish):
    proposals,derive=install(bank,columns,tool)
    path=raw/'scores/s38-midpoint-conditioning.tsv'
    old=iter(rows(path))if mode=='check'else None
    originals=len(bank.rows)
    check(originals==6007 and len(keys)==67,'wrong starting pool')
    proofs=[]
    report=[]
    prices=[]
    survivors=set()
    for key in keys:
        decisions={}
        for arm,spec,rounded in proposals(key):
            more,tags=derive(key,spec,rounded)
            model=SimpleNamespace(rows=bank.rows+more,copies=bank.copies)
            if old is None:
                record=dict(arm=arm,**next(generate(model,[key])))
            else:
                record=next(old)
                check(record['arm']==arm,'misplaced branch')
            proofs.append(record)
            claim=verify(model,key,record)
            decisions[arm]=claim['excluded']
            used=[(i-originals,z)for i,z in parse_terms(record['dual']).items()if i>=originals]
            for i,z in used:
                prices.append(dict(fixed=record['fixed'],arm=arm,index=i+originals,**tags[i],multiplier=z))
            report.append(dict(**claim,arm=arm,rows=len(more),positive=len(used)))
            if arm=='integer' and claim['excluded']:break
        check(decisions['unit']<=decisions['linear']<=decisions['integer'],'screen inconsistent')
        if not claim['excluded']:survivors.add(record['fixed'])
    if old is None:save(path,proofs)
    else:check(next(old,None)is None,'unused proof')
    publish(raw,mode,'conditional',report)
    publish(raw,mode,'condition-prices',prices)
    addresses={(r['sites'],r['caps']):r['fixed']for r in rows(raw/'scores/s38-sites-addresses.tsv')}
    examples={r['index']for r in rows(raw/'scores/s38-sites-allocations.tsv')
              if r['type']=='separated'and r['score']=='628'and r['midpoint']=='1'}
    present={addresses[r['sites'],r['caps']]for r in rows(raw/'scores/s38-sites-instances.tsv')
             if r['index']in examples}
    check(survivors==present and len(present)==len(examples)==2,'gap in the integer classification')
    print('Two surviving midpoint conditions',sorted(survivors),flush=True)
