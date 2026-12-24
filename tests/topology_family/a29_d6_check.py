"""Audit the A29 d6 joins, physical site bills and every named alias."""
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import product
from time import monotonic

from a26_marked import axes, check, key, read
from a26_marked_check import tau
from a26_marked_prices import hierarchy
from a28_d6 import MENUS, charts, load_raw
from a28_d6_check import bill, geometry, whole
from a29_d6 import (ACTIONS, INITIAL, PHYSICAL, PROFILES, STAGES, details,
                    layout, load_data, native)


def check_sums(p,groups,out):
    labels=STAGES
    # Reconstruct regional sums and the sequential incumbent directly
    # from named witness prices in their original rank and excess order.
    old={(key(r),int(r['extra'])):r for r in read(p.a28,'d6-receipts.tsv')}
    totals=Counter()
    changed=Counter()
    paths=Counter()
    num=Counter()
    summary=Counter()
    by_band=Counter()
    for ref,rank,x,y,e,v in details(out):
        num[ref]+=1
        check(rank==num[ref],'reordered result')
        row=groups[ref][rank-1]
        check((x,y,e)==row[1:4] and v[0]==row[-1],'changed witness identity')
        values=dict(zip(labels,v,strict=True))
        b='priced' if rank<=10000 else 'next' if rank<=20000 else 'rest'
        for name,value in values.items():
            totals[ref,e,name]+=value
            by_band[ref,e,b,name]+=value
        incumbent=v[0]
        for j,(_,field,_) in enumerate(ACTIONS):
            trial=values[field]
            if trial<incumbent:
                changed[j]+=1
                incumbent=trial
            paths[ref,e,j]+=incumbent
        check(incumbent==v[-1],'incomplete action path')
        stats=(1,v[1]<v[0],v[2]<v[0],v[3]<v[0],v[7]<min(v[2],v[3]),v[8]<v[4],
               v[9]<v[4],v[10]<min(v[8],v[9]),v[11]<v[10],v[12]<v[11],v[12]<v[0],not v[12])
        for j,value in enumerate(stats):summary[ref,b,j]+=value
    check(num=={r:len(group) for r,group in groups.items()},'incomplete row census')
    sweep=read(out,'d6-sweep.tsv')
    check(len(sweep)==9 and {(key(r),r['ranks']) for r in sweep}==
          set(product(MENUS,('priced','next','rest'))),'different bands')
    for r in sweep:
        check(list(map(int,list(r.values())[3:]))==[summary[key(r),r['ranks'],i] for i in range(12)],
              'wrong band total')
    known=set()
    expected=Counter()
    contributions=Counter()
    ranks=('priced','next','rest')
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        k,e=int(r['k']),int(r['extra'])
        prior=old[ref,e]
        check((ref,e) not in known and r['k']==prior['k'] and r['previous']==prior['joint']
              and r['untouched']==prior['untouched'],'different regional record')
        known.add((ref,e))
        unpriced=int(r['untouched'])
        for field in labels:
            check(unpriced+totals[ref,e,field]==int(r[field]),'different regional sum')
        for alias in p.aliases[ref]:
            i=k+e-p.meta[alias]
            if 0<=i<len(p.copies[alias]):
                weight=p.ways[alias]*p.copies[alias][i]
                for field in labels:
                    expected[alias,field]+=weight*int(r[field])
                    for band in ranks:
                        contributions[ref,band,field]+=weight*by_band[ref,e,band,field]
                for j in range(len(ACTIONS)):
                    expected[alias,j]+=weight*(unpriced+paths[ref,e,j])
    check(known==old.keys(),'uncovered region')
    for r,(ref,band) in zip(read(out,'d6-bands.tsv'),product(MENUS,ranks),strict=True):
        check((key(r),r['ranks'])==(ref,band) and
              all(int(r[f])==contributions[ref,band,f] for f in labels),'wrong band weights')
    baseline={key(r):int(r['joint']) for r in read(p.a28,'d6-ledgers.tsv')}
    ledger=read(out,'d6-ledgers.tsv')
    check(set(map(key,ledger))==baseline.keys() and len(ledger)==len(baseline),'missing alias')
    aggregate=Counter()
    progress=Counter()
    classes=Counter()
    for r in ledger:
        a=key(r)
        prev=baseline[a]
        def amount(field):
            return min(prev,expected[a,field]) if p.refs[a] in MENUS else prev
        for field in labels:
            n=amount(field)
            aggregate[field]+=n
            check(int(r[field])==n,'wrong class weight or cap')
        aggregate['classes']+=1
        aggregate['improved']+=int(r['joint'])<prev
        aggregate['zero']+=int(r['joint'])==0
        current=prev
        for j in range(len(ACTIONS)):
            v=amount(j)
            classes[j]+=v<current
            progress[j]+=v
            current=v
    final,=read(out,'d6-final.tsv')
    check(dict(aggregate)=={k:int(v) for k,v in final.items()},'global d6 mismatch')
    cost={r['profile']:int(r['products']) for r in read(out,'d6-profiles.tsv')}
    end=aggregate['previous']
    for j,(r,(name,field,algo)) in enumerate(zip(read(out,'d6-actions.tsv'),ACTIONS,strict=True)):
        start,end=end,progress[j]
        wanted=[name,algo,cost.get(algo,0),sum(num.values()),changed[j],classes[j],start,end,start-end]
        check(list(r.values())==list(map(str,wanted)),'different work trajectory')
    check(end==aggregate['joint'],'last action not final')
    print('d6 ledger and action totals independently verified',flush=True)


def native_replay(infos,ranks,out,engine):
    old,_=layout(infos,ranks,INITIAL)
    for (name,sites),summary in zip(PROFILES,read(out,'d6-profiles.tsv'),strict=True):
        index,menus=layout(infos,ranks,sites)
        # Permuting incident branches cannot change the named response.
        menus={i:[(n,tips[::-1],children[::-1]) for n,tips,children in nodes]
               for i,nodes in menus.items()}
        answer,stats=native(engine,len(sites),menus)
        check(stats==tuple(int(summary[k]) for k in ('stars','star_cells','products')),
              'native work discrepancy')
        for i,stored in enumerate(load_raw(out,name)):
            check(stored==answer[i],'wrong permuted profile')
        fibres=defaultdict(set)
        for word,value in old.items():fibres[value].add(index[word])
        split=sum(len(v)>1 for v in fibres.values())
        changed=sum(len({answer[k] for k in v})>1 for v in fibres.values())
        print(name,len(fibres),'old keys',split,'split',changed,'unequal responses',flush=True)


def singletons(infos,groups):
    """Screen the remaining mixed columns without using them in the bound."""
    for ref,info in infos.items():
        _,_,ids,_,q,_,factors=info
        factor=factors[0]
        rows=groups[ref]
        direct={x:hierarchy(factor,x)[0][-1][1] for x in {r[1] for r in rows}}
        for site in (634,2040):
            col=q[ids.index(site)]
            colors={i:c for i,c in enumerate(col) if factor[0]>>i&1}
            check(Counter(colors.values())=={1:1,2:29},'different singleton query')
            tip=next(i for i,c in colors.items() if c==1)
            # A buried singleton has one union below the root. Meeting
            # another pure majority branch forces the majority root mask.
            forced=[tip not in direct[r[1]] for r in rows]
            print(*ref,'forced left mask',site,sum(forced),'first 10k',sum(forced[:10000]),flush=True)


@lru_cache(maxsize=40000)
def cover_data(E,F,ii,remain):
    # Compute the cover price at every subset of incident question
    # vertices, retaining all distinctions, including dominated ones.
    G=set(E)|set(F)
    active=tuple(i for i,j in enumerate(ii) if any(e>>j&1 for e in G))
    costs={}
    for choice in product((False,True),repeat=len(active)):
        chosen=sum(1<<j for j,use in zip(active,choice) if use)
        paid=sum(1<<ii[j] for j in active if chosen>>j&1)
        costs[chosen]=remain-sum(tau(tuple(e for e in graph if not paid&e)) for graph in (E,F))
    visible=sum(1<<j for j in active)
    U=sum(1<<q for q in (0,2,4,5,6))
    S=(1<<7)-1
    billed=tuple(tuple(costs[(old|(k<<7))&visible] for old in (U,S)) for k in range(8))
    stronger=tuple((tuple(i for i in active if not mask>>i&1),ceiling)
                   for mask,ceiling in costs.items() if ceiling<costs[visible])
    return billed,stronger


def thresholds(A,B,ii,limit):
    f,u,v,cap735=bill(A,B,ii,limit)
    taken=((A[2]&B[3])|(A[3]&B[2]))&~(A[4]|B[4])
    a,b=(tuple(e for e in s[5] if not e&taken) for s in (A,B))
    price=cover_data(a,b,ii,limit-A[0]-B[0]-taken.bit_count())
    check(price[0][0]==(u,v),'lost A28 allowance')
    return f,cap735,price


def state_tables(left,right):
    @lru_cache(maxsize=30000)
    def first(x,obs,charges):
        _,full,partial=left[x]
        hist=Counter()
        for source in (full,partial):
            for row in source:
                if len(row)==9:
                    a,b,c,d,e,l,r,t,n=row
                    shared=(c,d,r,t)
                else:
                    a,b,e,l,n=row
                    shared=None if b>4 or l>5 else ()
                values=whole((a,b),obs[0]),whole((e,l),obs[1])
                if all(s<=cap for s,(f,cap) in zip(values,charges)):
                    added=tuple(max(0,s-f) for s,(f,cap) in zip(values,charges))
                    hist[added,shared]+=n
        return tuple(hist.items())
    @lru_cache(maxsize=30000)
    def second(y,obs,charges):
        hist=Counter()
        for raw in right[y]:
            # Apply the same physical reading to each copy with its own
            # charge and cap. Retain all separate occurrences in the bill.
            vector=[(raw[j],raw[j+1]) for j in (0,2,4,10,12,12)]
            values=[whole(cell,opp) for cell,opp in zip(vector,obs)]
            if any(s>c for s,(f,c) in zip(values[:3],charges)):continue
            due=tuple(max(0,s-f) for s,(f,c) in zip(values,charges))
            admitted=sum(1<<j for j,(s,(f,c)) in enumerate(zip(values[3:],charges[3:])) if s<=c)
            hist[due,raw[6:10],admitted]+=raw[-1]
        return tuple(hist.items())
    return first,second


def shared_explanations(x,y,obs,terms):
    # Return all lower estimates for the two real shared excesses. The
    # interrupted left cell exposes at most two overflow explanations.
    (a,c),(b,h)=terms
    u,s,v,t=y
    if x:
        l,i,r,j=x
        p=whole((v,t),(i,l))
        q=whole((u,s),(j,r))
        if p<=c and q<=h:yield max(0,p-a),max(0,q-b)
        return
    p=whole((v,t),obs[0])
    q=whole((u,s),obs[1])
    if p>c or q>h:return
    if x is None:
        yield max(0,p-a),max(0,q-b)
    else:
        if s+5<=h:yield max(0,p-a),max(0,s+5-b)
        if t+5<=c:yield max(0,t+5-a),max(0,q-b)


@lru_cache(maxsize=90000)
def admitted(extra,hard,paid,spent,tests):
    result=0
    for i,(u,v) in enumerate(tests):
        if i&~hard:continue
        debit=sum(z for j,z in enumerate(extra) if i>>j&1)
        if debit<=min(u-paid,v-spent) and all(result>>j&1 for j in range(i) if j&i==j):
            result|=1<<i
    return result


@lru_cache(maxsize=50000)
def replay(left,right,obs,terms,limits):
    tests,more=limits
    mass=Counter()
    joint=0
    for ((x,l),a),((y,r,hard),b) in product(left,right):
        old=sum(x)+sum(y[:3])
        if old>tests[0][0]:continue
        flags=0
        allowed=False
        for i,j in shared_explanations(l,r,obs,terms):
            if old+i+j>tests[0][1]:continue
            mask=admitted(y[3:],hard,old,old+i+j,tests)
            flags|=mask
            if mask>>7&1:
                fees=(x[0],i,x[1],j,*y)
                charge=sum(fees)
                if all(charge-sum(fees[s] for s in omitted)<=h for omitted,h in more):
                    allowed=True
        if flags:
            mass[flags]+=a*b
            if allowed:joint+=a*b
    def count(need):return sum(n for k,n in mass.items() if k&need==need)
    base,A,B,AB,C,AC,BC,ten=(count(1<<i) for i in range(8))
    return (base,A,B,C,min(A,B,C),AB,AC,BC,min(AB,AC,BC),
            count(0b00010110),count(0b01111111),ten,joint)


def verify_menu(p,ref,info,group,records_,data):
    start=monotonic()
    _,k,ids,_,q,forces,factors=info
    ii=tuple(ids.index(s) for s in PHYSICAL)
    wanted={r[1:3] for r in group}
    old=axes(info,ref)
    cuts={(x,y):dict(zip(old,caps,strict=True)) for x,y,d,caps in charts(p,ref) if (x,y) in wanted}
    sides=[]
    for j,factor in enumerate(factors):
        words={r[1+j] for r in group}
        sides.append({w:geometry(factor,w,q,ii) for w in sorted(words)})
    first,second=state_tables(*data)
    for index,row in enumerate(group,1):
        _,x,y,e,_,_,_,h,_,wide,*_=row
        label,i,word,other,excess,actual=next(records_)
        check((label,i,word,other,excess)==(ref,index,x,y,e),'wrong replay row')
        u,v=sides[0][x],sides[1][y]
        floors,cap735,price=thresholds(u,v,ii,2*len(q)-k-e)
        check(h==cap735,'changed threshold at 735')
        terms=tuple((floors[j],h if j==2 else cuts[x,y][site]-e) for j,site in enumerate(ii))
        pos=(4,5,6,7,8,9)
        L=first((ref,x),(v[6][0],v[6][2]),(terms[0],terms[2]))
        R=second((ref,y),tuple(u[6][j] for j in pos),tuple(terms[j] for j in pos))
        raw=replay(L,R,(u[6][1],u[6][3]),(terms[1],terms[3]),price)
        check([min(wide,t) for t in raw]==actual,('different physical extension',ref,index,actual,raw))
    for f in (first,second,cover_data,replay,admitted):f.cache_clear()
    print(*ref,'independent extensions',len(group),round(monotonic()-start,1),'seconds',flush=True)


def audit(p,infos,groups,out,engine,all_rows=True):
    check_sums(p,groups,out)
    native_replay(infos,groups,out,engine)
    singletons(infos,groups)
    data=load_data(p,infos,groups,out)
    if not all_rows:return
    records_=details(out)
    for ref in MENUS:
        verify_menu(p,ref,infos[ref],groups[ref],records_,data)
    check(next(records_,None) is None,'unaccounted price')
