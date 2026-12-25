"""Reduce a strict minimax improvement and replay every price, name and deletion."""
from collections import Counter
from itertools import combinations,product
from pathlib import Path
import sys
import numpy as np
from campaign import table
from optimal import check
from u29_region import pair,project,encode,productions
from u30_run import rows
from u31_windows import Local
from u32_support import support
from u35_census import Panel,measure,alignment,text
from u35_examples import raw,clades
from u35_walk import solve
from u37_contingent import dynamic,literal,scan


def drop(x,i):
    return int(x)&((1<<i)-1)|(int(x)>>(i+1))<<i


def smaller(t,i):
    def lower(z):
        if len(z)==1:return (drop(z[0],i),)
        return pair(*map(lower,z[1:]))
    return lower(project(t,(t[0]^(1<<i),)))


def prices(build,panel,seed,cols):
    fan=[i for i,t in enumerate(panel.full) if len(clades(seed)-clades(t))==1]
    check(list(panel.fan[panel.id[seed]])==fan,'different NNI fan')
    receipts=[]
    fees=np.zeros((len(cols),1+len(cols[0])*panel.n),dtype=np.int64)
    for i,words in enumerate(cols):
        n=panel.n
        r=Local(raw(dict(ua='A'*len(words),tips=','.join(alignment(n,words)),start=encode(seed))))
        scores=[r.price(t) for t in panel.full]
        best=min(scores)
        names=[t for t,v in zip(panel.full,scores)if v==best]
        receipts.append([r.score,*[scores[j]for j in fan]])
        for cap in {min(r.score,v) for v in receipts[-1]}:
            result,debit,lines,_=solve(build,r,2,cap,100000)
            check(result['price']==best and result['count']==len(names) and
                  support(lines,str(len(lines)),r.all+1)[1]==Counter((a,b) for t in names
                      for _,a,b in productions(t)),'different named support')
            fees[i,cap]=debit
    return np.array(receipts),fees


def pair_charge(p,b):
    # For two worlds the first informative read can be moved to
    # the front. Until then both worlds have paid the same subset.
    # After that read the optimal extra subset is known.
    fixed=int(b.max(axis=1).min())
    value=fixed
    for j in np.flatnonzero(p[0,1:]!=p[1,1:]):
        costs=b[(np.arange(len(b))>>j)&1==1].min(axis=0)
        value=min(value,int(costs.max()))
    return fixed,value


def pairs(binary,build,out):
    tests=[]
    first=[]
    for n in range(3,6):
        panel=Panel(n)
        cols=np.arange(1<<n)[:,None]
        all_prices=panel.base.copy()
        _,_,fees,_,_=measure(binary,n,cols,all_prices)
        totals=Counter()
        for seed,fan in enumerate(panel.own):
            p=all_prices[:,fan]
            b,_,_=scan(n,p,fees[:,:,1],1)
            for i,j in combinations(range(len(cols)),2):
                if p[i,0]!=p[j,0]:continue
                q=p[[i,j]]
                costs=b[:,[i,j]]
                fixed,value=pair_charge(q,costs)
                totals['tests']+=1
                if fixed>value:
                    if not totals['hit']:
                        check(literal(q,costs,(0,1),0)[:2]==(fixed,value),'pair proof')
                        prices0,fees0=prices(build,panel,panel.full[seed],cols[[i,j]])
                        x,_,_=scan(n,prices0,fees0,1)
                        check(np.array_equal(x,costs),'independent pair')
                        first.append((n,seed,i,j,fixed,value,text(q[0]),text(q[1])))
                    totals['hit']+=1
                    totals['gain']=max(totals['gain'],fixed-value)
        tests.append((n,len(cols),len(panel.full),totals['tests'],totals['hit'],totals['gain']))
    table(out/'contingent-binary.tsv','n columns seeds pairs strict biggest',tests)
    table(out/'contingent-binary-first.tsv','n seed first second fixed adaptive prices1 prices2',first)


def small_cases(build,seed,words,out):
    cases=[]
    def visit(t,digits,name,steps):
        panel=Panel(t[0].bit_length())
        p,h=prices(build,panel,t,digits)
        b,o,_=scan(panel.n,p,h,1)
        if p[0,0]!=p[1,0]:
            result=('-',)*4
            improve=False
        else:
            result=literal(p,b,(0,1),0)
            check(result[:2]==pair_charge(p,b),'different minimax')
            improve=result[0]>result[1]
        cases.append((name,panel.n,encode(t),text([d[0] for d in digits]),text(p[0]),text(p[1]),
                      text(b[:,0]),text(b[:,1]),int(o.max()),*result,int(improve)))
        if improve and panel.n>3:
            for i in range(panel.n):
                visit(smaller(t,i),[[drop(z[0],i)]for z in digits],name+'.'+str(i),steps+1)
    visit(seed,words,'r',0)
    table(out/'contingent-small.tsv','path n tree masks first second bills1 bills2 oracle fixed adaptive '
          'mask read improves',cases)


def run(binary,build,out):
    base=next(r for r in rows(out/'contingent-first.tsv')if r['goal']=='worst')
    n,w,seed,entry=(int(base[k])for k in ('n','width','seed','price'))
    check((n,w)==(5,2),'changed first minimax example')
    panel=Panel(n)
    cols,all_prices,_=panel.inputs(w)
    _,_,fees,_,_=measure(binary,n,cols,all_prices)
    paid=all_prices[:,panel.own[seed]]
    bills,oracle,_=scan(n,paid,fees[:,:,1],1)
    rows0=tuple(int(i)for i in np.flatnonzero(paid[:,0]==entry))
    def compare(indices):
        return literal(paid,bills,indices,0)
    fixed,adaptive,_,_=compare(rows0)
    check(fixed>adaptive and (fixed,adaptive)==(int(base['fixed']),int(base['adaptive'])),'wrong policy')
    members=rows0
    for i in reversed(rows0):
        trial=tuple(j for j in members if i!=j)
        f,a,_,_=compare(trial)
        if f>a:members=trial
    for k in range(2,len(members)):
        winner=None
        for trial in combinations(rows0,k):
            f,a,_,_=compare(trial)
            if f>a:
                winner=trial
                break
        if winner:
            members=winner
            break
    seed=panel.full[seed]
    cases=[]
    detail=[]
    def record(label,index,panel,start,words):
        p,h=prices(build,panel,start,words)
        b,o,_=scan(panel.n,p,h,1)
        if p[:,0].min()!=p[:,0].max():
            cases.append((label,index,'different',*['-']*5))
            return
        f,a,mask,first=literal(p,b,range(len(words)),0)
        if label=='source':
            check(f>a and np.array_equal(b,bills[:,members]),'unreplayable decision')
            for j,(digits,prices0)in enumerate(zip(words,p,strict=True)):
                detail.append((j,encode(start),text(digits),','.join(alignment(n,digits)),
                                text(prices0),text(b[:,j]),o[j]))
        cases.append((label,index,'improves'if f>a else'equal',int(o.max()),f,a,mask,first))
    words=cols[list(members)]
    record('source',0,panel,seed,words)
    for i in range(len(words)):
        record('member',i,panel,seed,np.delete(words,i,axis=0))
    small=Panel(n-1)
    for i in range(n):
        record('tip',i,small,smaller(seed,i),[tuple(drop(m,i)for m in x)for x in words])
    for kept in product(range(w),repeat=len(words)):
        record('keep',text(kept),panel,seed,[(digits[i],)for i,digits in zip(kept,words,strict=True)])
    check(any(r[0]=='keep' and r[2]=='improves' for r in cases),'lost reduction')
    check(len(words)==2 and not any(r[0] in ('member','tip') and r[2]=='improves'
                                    for r in cases),'other deletion')
    one=next(z for z in cases if z[0]=='keep'and z[2]=='improves')
    sample=[[int(d[j])] for d,j in zip(words,map(int,one[1].split(',')),strict=True)]
    small_cases(build,seed,sample,out)
    pairs(binary,build,out)
    table(out/'contingent-witness.tsv','row seed columns tips prices bills oracle',detail)
    table(out/'contingent-edits.tsv','axis index outcome oracle fixed adaptive mask first',cases)
    print('reduced',len(rows0),len(members),len(cases),cases[0],flush=True)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
