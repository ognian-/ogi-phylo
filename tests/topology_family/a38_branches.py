"""Which four-site midpoint conflicts can reach the d10 allocation problem?

Separate the unconditional bank, its fractional relaxation and actual integer
proposals. No feasible allocation is an existence proof for a physical tree.
"""
from collections import Counter,defaultdict
from itertools import combinations
from pathlib import Path
import sys
from optimal import check
from a38_sites import rows,alignment,projected
from a19_repack_rows import Bank,terms,parse_terms
from t29_live_open import save


def targets(raw):
    holes=defaultdict(list)
    for r in rows(raw/'symbolic/s38-sites-midpoints.tsv'):
        w=int(r['support'])
        v=tuple(map(int,r['caps'].split(',')))
        check(r['equal']=='1' and sorted(v)in ([2]*4,[2,2,2,3]),'different cap')
        holes[w].append(v)
    check(Counter(map(len,holes.values()))=={1:183,2:54},'midpoint supports')
    return holes


def step(group,sp,pos,full):
    mask=sp[pos]
    return [g&(full^mask)for g in group]+[g&mask for g in group]


def exposed(n,columns,holes):
    full=(1<<(n+1))-1
    sp={i:int(v,2)for i,v in columns.items()}
    keys=list(sp)
    priors={projected(w,(0,1,2))for w in holes}
    pairs={(a,b):step(step([full],sp,a,full),sp,b,full)for a,b in combinations(keys,2)}
    for t,c in enumerate(keys):
        for a,b in combinations(keys[:t],2):
            cells=step(pairs[a,b],sp,c,full)
            p=sum(1<<i for i,g in enumerate(cells)if g)
            if p not in priors:continue
            for d in keys[t+1:]:
                w=sum(1<<i for i,g in enumerate(step(cells,sp,d,full))if g)
                for budget in holes.get(w,()):
                    yield (a,b,c,d),w,budget


def generate(bank,conditions):
    # Floating point chooses primal and dual candidates. Round upward and
    # repair any small primal deficits. The separate integer verifier checks
    # the complete row load and chooses the actual common denominator.
    import numpy as np
    from scipy.optimize import linprog
    from scipy.sparse import coo_array
    keys=list(bank.copies)
    idx={v:i for i,v in enumerate(keys)}
    i,j,val=zip(*((i,idx[j],c)for i,(a,b)in enumerate(bank.rows)for j,c in a))
    a=coo_array((-np.asarray(val,dtype=float),(i,j)),shape=(len(bank.rows),len(idx))).tocsc()
    b=np.asarray([-rhs for _,rhs in bank.rows],float)
    c=np.asarray(list(bank.copies.values()),float)
    scale=10**9
    for target in conditions:
        fixed=dict(target)
        bounds=[(fixed.get(j,0),fixed.get(j,None))for j in keys]
        r=linprog(c,A_ub=a,b_ub=b,bounds=bounds,method='highs')
        check(r.success,'need primal and dual proposals')
        x={k:scale*fixed[k]if k in fixed else max(0,round(float(z)*scale))
           for k,z in zip(keys,r.x,strict=True)}
        for row,rhs in bank.rows:
            left=scale*rhs-sum(q*x[i]for i,q in row)
            if left>0:
                i,q=next((i,q)for i,q in row if i not in fixed)
                x[i]+=(left+q-1)//q
        y={i:max(0,round(-float(z)*scale))for i,z in enumerate(r.ineqlin.marginals)}
        yield dict(fixed=terms(fixed),scale=scale,
                   primal=terms({i:z for i,z in x.items()if z}),dual=terms({i:z for i,z in y.items()if z}))


def verify(bank,target,r):
    fixed=dict(target)
    scale=int(r['scale'])
    check(terms(fixed)==r['fixed'] and scale>0,'wrong target')
    x=parse_terms(r['primal'])
    y=parse_terms(r['dual'])
    check(set(x)<=bank.copies.keys() and all(x.get(j,0)==v*scale for j,v in fixed.items()) and
          all(sum(q*x.get(i,0)for i,q in a)>=b*scale for a,b in bank.rows),'violated row')
    upper=sum(z*bank.copies[j]for j,z in x.items())
    load=Counter()
    total=0
    for j,u in y.items():
        check(0<=j<len(bank.rows),'unknown inequality')
        row,rhs=bank.rows[j]
        total+=u*rhs
        for i,k in row:load[i]+=u*k
    den=max([scale]+[(l+bank.copies[i]-1)//bank.copies[i]for i,l in load.items()if i not in fixed])
    lower=total+sum((den*bank.copies[i]-load[i])*v for i,v in fixed.items())
    check(0<=upper*den-lower*scale<=scale*den//10000,'unmatched primal and dual')
    # A conditional lower bound above 253 excess excludes equality.
    # Otherwise exhibit a feasible rational point, without rounding it to a tree.
    check(lower>253*den or upper<=253*scale,'indeterminate screen')
    return dict(fixed=r['fixed'],lb=lower,lb_den=den,ub=upper,ub_den=scale,
                excluded=int(lower>253*den))


def publish(raw,mode,name,seq):
    f=raw/'scores'/f's38-sites-{name}.tsv'
    if mode=='run':save(f,seq)
    else:check(rows(f)==[{k:str(v)for k,v in r.items()}for r in seq],'different '+name)


def parse(raw):
    return tuple(map(int,raw.split(',')))


def scan(bank,raw,mode,tool,n,columns,addresses):
    """Check proposed allocations, including an independently verified price
    for every non-midpoint rejection. Feed only the six seed lists' rows
    back to the continuous relaxation.
    """
    import subprocess as sp
    from a38_vectors import decode,fits,string,proved
    from s38_prices import dot
    from functools import cache
    from itertools import product
    from math import comb,gcd
    cases=rows(Path(__file__).with_name('a38_allocations.tsv'))
    check(len(cases)==9 and len({r['excess']for r in cases})==len(cases),'missing allocation')
    # The native routine suppresses individual rows for the first two
    # controls. Put two more copies of the first allocation there and
    # verify all of their group totals against the detailed copy.
    requests=[f'{n+1} {len(columns)} {len(cases)+2}']+[f'{i} {v}'for i,v in columns.items()]
    budgets=[]
    for k,r in enumerate(cases):
        cost=int(r['score'])
        x=parse_terms(r['excess'])
        check(cost==bank.base+sum(bank.copies[i]*v for i,v in x.items()) and
              all(sum(q*x.get(i,0)for i,q in a)>=b for a,b in bank.rows),'bad allocation')
        check(r['type']==('seed'if k<6 else 'separated') and
              cost in ((628,)if k<6 else (628,629)),'wrong study')
        budgets.append({i:1+x.get(bank.owner[i],0)for i in columns})
    for budget in [budgets[0],budgets[0],*budgets]:
        requests.append(' '.join(str(v)for v in budget.values()))
    report=sp.run([tool,'paid'],input='\n'.join(requests)+'\n',text=True,check=True,stdout=sp.PIPE)
    failures=[]
    totals=defaultdict(dict)
    for line in report.stdout.splitlines():
        if line.startswith('failure'):
            failures.append(tuple(map(int,line.split()[1:])))
        else:
            k,s,num,*_=map(int,line.split())
            check(s not in totals[k]and 0<=s<6,'duplicate group')
            totals[k][s]=num
    check(set(totals)==set(range(len(cases)+2)) and totals[0]==totals[1]==totals[2] and
          all(len(t)==6 and sum(t.values())==comb(len(columns),4)for t in totals.values()),
          'missing quartets')
    mids={(int(r['support']),parse(r['caps'])):(parse(r['left']),parse(r['right']))
          for r in rows(raw/'symbolic/s38-sites-midpoints.tsv')}
    locations={(parse(r['sites']),r['support'],parse(r['caps']))for r in addresses}
    wanted={r[2]for r in failures}
    fronts={w:f for w,_,_,_,_,_,_,f,_ in decode(tool)if w in wanted}
    weights=sorted((p for p in product(range(5),repeat=4)if gcd(*p)==1),key=lambda p:(max(p),sum(p),p))
    @cache
    def separator(w,x):
        for p in weights:
            rhs=proved(fronts[w],p)
            if dot(p,x)<rhs:return p,rhs
        raise AssertionError('missing linear price')
    seen=set()
    counts=Counter()
    witnessed=[]
    ledger={}
    hits=Counter()
    for k,s,w,*args in failures:
        i=k-2
        sites=tuple(args)
        check(0<=i<len(cases) and 1<=s<6 and (i,sites)not in seen and
              sorted(set(sites))==args,'duplicate failure')
        seen.add((i,sites))
        x=tuple(budgets[i][h]for h in sites)
        check(w==sum(1<<int(''.join(reversed(t)),2)for t in set(zip(*(columns[h]for h in sites),strict=True)))
              and not any(fits(q,x)for q in fronts[w]),'false rejection')
        counts[i,s]+=1
        if (w,x)in mids:
            a,b=mids[w,x]
            check(s==5 and (sites,w,x)in locations and a in fronts[w]and b in fronts[w]and
                  all(u+v==2*z for u,v,z in zip(a,b,x,strict=True)),'incorrect midpoint')
            witnessed.append(dict(index=i,score=cases[i]['score'],sites=string(sites),support=w,
                                   caps=string(x),left=string(a),right=string(b)))
            counts[i,6]+=1
        else:
            check(i<6,'the proposed midpoint also fails a linear test')
            p,rhs=separator(w,x)
            co=Counter()
            for a,b in zip(sites,p,strict=True):
                if b:co[bank.owner[a]]+=b
            row=tuple(sorted(co.items())),rhs-sum(p)
            hits[row]+=1
            if row not in ledger:
                ledger[row]=dict(index=i,sites=string(sites),support=w,caps=string(x),weights=string(p),
                                 paid=dot(p,x),minimum=rhs,row=terms(co),rhs=rhs-sum(p))
    results=[]
    for i,r in enumerate(cases):
        t=totals[i+2]
        check(all(t[s]==counts[i,s]for s in range(1,6))and counts[i,6]>0 and
              (i<6)==(sum(t[s]for s in range(1,6))>counts[i,6]),'wrong obstruction')
        results.append(dict(index=i,type=r['type'],score=r['score'],possible=t[0],pair=t[1],triple=t[2],
                            triple_joint=t[3],scalar=t[4],linear=t[5]-counts[i,6],midpoint=counts[i,6]))
    publish(raw,mode,'allocations',results)
    publish(raw,mode,'instances',witnessed)
    publish(raw,mode,'separators',[dict(**r,hits=hits[k])for k,r in ledger.items()])
    return list(ledger)


def price(bank,keys,group,raw,mode,variant):
    path=raw/'scores'/f's38-midpoint-{variant}.tsv'
    if mode=='run':save(path,list(generate(bank,keys)))
    results=[]
    for key,r in zip(keys,rows(path),strict=True):
        proof=verify(bank,key,r)
        results.append(dict(**proof,instances=len(group.get(key,()))))
    publish(raw,mode,'packing'if variant=='base'else 'extended',results)
    return {r['fixed'] for r in results if r['excluded']}


def damage(bank,raw,mode,keys,excluded):
    # Exercise both sides of the decision on genuine fixed-charge receipts.
    entries={r['fixed']:r for r in rows(raw/'scores/s38-midpoint-base.tsv')}
    result=[]
    for closed in (True,False):
        key=next(k for k in keys[1:]if (terms(dict(k))in excluded)==closed)
        row=entries[terms(dict(key))]
        check(verify(bank,key,row)['excluded']==closed,'bad control')
        x=parse_terms(row['primal'])
        x[key[0][0]]+=1
        for test,change,reason in (
            ('foreign_target',{'fixed':'-'},'wrong target'),
            ('zero_denominator',{'scale':'0'},'wrong target'),
            ('changed_charge',{'primal':terms(x)},'violated row'),
            ('unknown_row',{'dual':terms({len(bank.rows):1})},'unknown inequality'),
            ('empty_dual',{'dual':'-'},'unmatched primal and dual')):
            try:
                verify(bank,key,{**row,**change})
            except AssertionError as error:
                check(str(error)==reason,'unexpected rejection')
                result.append(dict(fixed=row['fixed'],excluded=int(closed),test=test,reason=reason.replace(' ','_')))
            else:raise AssertionError('damaged certificate accepted')
    publish(raw,mode,'damage',result)


def execute(data,raw,mode,tool,screen):
    check(mode in ('check','run'),'bad mode')
    holes=targets(raw)
    totals=[]
    for name in ('d2','d6','d10'):
        census={int(r['support']):int(r['cases'])for r in rows(raw/'scores'/f'{name}-binary.tsv')}
        common=holes.keys()&census.keys()
        totals.append(dict(case=name,supports=len(common),selections=sum(census[w]for w in common),
                           disjunctions=sum(census[w]*len(holes[w])for w in common)))
    publish(raw,mode,'incidence',totals)
    bank=Bank(data)
    check(len(bank.rows)==6007 and bank.base==375 and len(bank.copies)==180,'different unconditional model')
    n,_,columns=alignment(data,raw/'scores','d10')
    selections=[]
    group=defaultdict(list)
    for sites,w,caps in exposed(n,columns,holes):
        case=tuple(sorted((bank.owner[i],p-1)for i,p in zip(sites,caps,strict=True)))
        check(len(dict(case))==4,'aliased columns')
        group[case].append(sites)
        selections.append(dict(sites=','.join(map(str,sites)),support=w,caps=','.join(map(str,caps)),
                               fixed=terms(dict(case))))
    check(len(selections)==totals[-1]['disjunctions']==110 and len(group)==108 and
          len({r['sites']for r in selections})==totals[-1]['selections']==96,'missing address')
    publish(raw,mode,'addresses',selections)
    keys=[(),*sorted(group)]
    base=price(bank,keys,group,raw,mode,'base')
    damage(bank,raw,mode,keys,base)
    extra=scan(bank,raw,mode,tool,n,columns,selections)
    import a38_projection
    from s38_facets import physical
    publish(raw,mode,'linear',physical(raw))
    a38_projection.run(bank,columns,tool,[key for key in keys[1:]if terms(dict(key))not in base],
                       raw,mode,generate,verify,publish)
    import s38_midpoints
    publish(raw,mode,'physical-cores',s38_midpoints.physical(raw,columns))
    import a38_screen
    a38_screen.test(bank,data,raw,mode,screen,n,columns,publish)
    bank.rows.extend(extra)
    added=price(bank,keys,group,raw,mode,'extra')
    check(base<=added and '-'not in added,'wrong direction')
    print('Four-site midpoint conditions',len(group),'excluded',len(base),'then',len(added))


if __name__=='__main__':execute(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3],sys.argv[4],sys.argv[5])
