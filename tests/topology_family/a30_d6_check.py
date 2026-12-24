"""Reconstruct the A30 d6 charges without price schedules or omission pruning."""
from collections import Counter
from functools import lru_cache
from itertools import product
from time import monotonic

from a26_marked import axes, check, key, read
from a26_marked_check import tau
from a28_d6 import MENUS, charts, weights
from a28_d6_check import geometry, whole
from a29_d6 import details as previous
from a29_d6_check import shared_explanations, singletons, state_tables
from a30_d6 import ACTIONS, PHYSICAL, PROFILES, STAGES, check_projections, details, load_data, profile


def check_sums(p,groups,out):
    labels=STAGES
    last=previous(p.a29)
    # Reconstruct regional sums and the sequential incumbent directly
    # from named witness prices in their original rank and excess order.
    old={(key(r),int(r['extra'])):r for r in read(p.a29,'d6-receipts.tsv')}
    totals=Counter()
    changed=Counter()
    paths=Counter()
    num=Counter()
    summary=Counter()
    by_band=Counter()
    for ref,rank,x,y,e,v in details(out):
        num[ref]+=1
        check(rank==num[ref],'reordered result')
        a,b,left,right,extra,row=next(last)
        check((a,b,left,right,extra)==(ref,rank,x,y,e),"different A29 identity")
        check((x,y,e)==groups[ref][rank-1][1:4] and v[0]==row[-1],'changed witness identity')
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
        stats=(1,v[1]<v[0],v[2]<v[0],v[4]<v[3],v[5]<v[4],v[6]<v[5],v[7]<v[5],
               v[9]<v[8],v[10]<v[9],v[11]<v[10],v[11]<v[0],not v[11])
        for j,value in enumerate(stats):summary[ref,b,j]+=value
    check(next(last,None) is None,"unused A29 row")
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
    baseline={key(r):int(r['joint']) for r in read(p.a29,'d6-ledgers.tsv')}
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


def side_data(factor,word,q,ii,slots):
    # Derive all site floors and the union of minimizing root states via
    # the exact single-column count recurrence on every named hierarchy.
    raw=geometry(factor,word,q,tuple(range(len(q))))
    charges=tuple(sum(raw[1][k] for k in group) for group in slots)
    return raw[0],tuple(raw[1][k] for k in ii),*raw[2:6],tuple(raw[6][k] for k in ii),charges


def thresholds(left,right,ii,limit,offers):
    mismatch=((left[2]&right[3])|(left[3]&right[2]))&~(left[4]|right[4])
    a,b=(tuple(x for x in side[5] if not x&mismatch) for side in (left,right))
    fees=tuple(left[1][j]+right[1][j]+int(bool(mismatch>>k&1)) for j,k in enumerate(ii))
    balance=limit-left[0]-right[0]-mismatch.bit_count()
    rates=[]
    for j,(gain,support) in enumerate(offers):
        assigned=left[7][j]+right[7][j]+(support&mismatch).bit_count()
        spare=balance+assigned-gain-2*support.bit_count()
        if spare<balance:rates.append((support,spare))
    return fees,(a,b,ii,balance,tuple(rates))


@lru_cache(maxsize=60000)
def overlap(a,b):
    def incident(edges):
        ans=0
        for edge in edges:ans|=edge
        return ans
    return incident(a)&incident(b)


@lru_cache(maxsize=200000)
def residual(a,b,chosen,disputed):
    """The maximum cover bill after subtracting the omitted payments.

    A vertex pays at most one unit per graph. Any payment >= 2 can
    safely stay selected, as can an amount of one at a vertex present
    in at most one graph. The rest each cost one to leave out.
    """
    high=0
    omit=disputed
    while True:
        skip=chosen^omit
        due=sum(tau(tuple(e for e in G if not e&skip)) for G in (a,b))
        high=max(high,due-omit.bit_count())
        if not omit:return high
        omit=(omit-1)&disputed


@lru_cache(maxsize=160000)
def eligible(costs,required,tariff):
    a,b,ii,allowance,rates=tariff
    # Only strictly positive charges need enter the panel. Keep their
    # physical ids, including every repeated projected reading.
    shared=overlap(a,b)
    positive=tuple((j,1<<ii[j],v) for j,v in enumerate(costs) if v)
    def fits(extra,support=0,room=allowance):
        chosen=support
        disputed=0
        for j,bit,due in positive:
            if j>=10 and not (extra>>(j-10)&1) or bit&support:continue
            room-=due
            if room<0:return False
            chosen|=bit
            if due==1 and bit&shared:disputed|=bit
        return residual(a,b,chosen,disputed)<=room
    if not fits(0):return 0
    result=1
    if required&1 and fits(1):result|=2
    if required&2 and fits(2):result|=4
    if result==7 and fits(3):
        result|=8
        if fits(7):result|=16
        if fits(11):result|=32
        if result==63 and fits(15):
            result|=64
            if all(fits(15,support,room) for support,room in rates):result|=128
    return result


def responses(left,right):
    first=state_tables(left,{})[0]
    @lru_cache(maxsize=10000)
    def whole_scores(word,opposite):
        hist=Counter()
        for row in right[word]:
            # Same right masks at 657, 1842 and 634. Same at 192 and
            # 2040. Opposite scores and masks come from separate curves.
            observations=((row[j],row[j+1]) for j in (0,2,4,10,12,12,12,4,14,16))
            scores=tuple(map(whole,observations,opposite))
            hist[scores,row[6:10]]+=row[-1]
        return tuple(hist.items())
    @lru_cache(maxsize=30000)
    def second(word,opposite,floors,caps,ceiling):
        hist=Counter()
        for (scores,shared),n in whole_scores(word,opposite):
            if any(s>c for s,c in zip(scores[:6],caps)):continue
            added=tuple(max(0,s-f) for s,f in zip(scores,floors,strict=True))
            if sum(added[:6])>ceiling:continue
            allowed=sum(1<<j for j,(s,c) in enumerate(zip(scores[6:],caps[6:])) if s<=c)
            hist[added,shared,allowed]+=n
        return tuple(hist.items())
    return first,second,whole_scores


@lru_cache(maxsize=60000)
def replay(left,right,obs,terms,tariff):
    mass=Counter()
    for ((x,l),a),((y,r,hard),b) in product(left,right):
        old=sum(x)+sum(y[:6])
        if old>tariff[3]:continue
        flags=0
        for i,j in shared_explanations(l,r,obs,terms):
            if old+i+j<=tariff[3]:
                flags|=eligible((x[0],i,x[1],j,*y),hard,tariff)
        if flags:mass[flags]+=a*b
    def count(need):return sum(n for k,n in mass.items() if k&need==need)
    base,first,second,pair,left,right,both,joint=(count(1<<i) for i in range(8))
    return (base,first,second,min(first,second),count(6),pair,left,right,min(left,right),
            count(48),both,joint)


def verify_menu(p,ref,info,group,records_,data,exposure):
    start=monotonic()
    _,k,ids,offers,q,forces,factors=info
    ii=tuple(ids.index(s) for s in PHYSICAL)
    wanted={r[1:3] for r in group}
    old=axes(info,ref)
    cuts={(x,y):dict(zip(old,caps,strict=True)) for x,y,d,caps in charts(p,ref) if (x,y) in wanted}
    slots=[tuple(j for j in range(len(q)) if mask>>j&1) for _,mask in offers]
    sides=[]
    for j,factor in enumerate(factors):
        words={r[1+j] for r in group}
        sides.append({w:side_data(factor,w,q,ii,slots) for w in sorted(words)})
    print(*ref,'independent minima',round(monotonic()-start,1),'seconds',flush=True)
    first,second,whole_scores=responses(*data)
    direct=Counter()
    money=weights(p,ref)
    selected=sum(1<<j for j in ii)
    inherited=sum(1<<j for j in ii[:10])
    screen=Counter()
    @lru_cache(maxsize=20000)
    def unpriced(graph):
        used=0
        for edge in graph:
            if not edge&selected:used|=edge
        return tuple(ids[i] for i in range(len(ids)) if used>>i&1)
    for index,row in enumerate(group,1):
        _,x,y,e,_,_,_,h,_,wide,*_=row
        label,i,word,other,excess,actual=next(records_)
        check((label,i,word,other,excess)==(ref,index,x,y,e),'wrong replay row')
        u,v=sides[0][x],sides[1][y]
        floors,price=thresholds(u,v,ii,2*len(q)-k-e,offers)
        if ref==MENUS[0] and index<=1000:
            touched=0
            for edge in price[0]+price[1]:touched|=edge
            screen.update(ids[j] for j in range(len(ids)) if touched>>j&1)
        caps=tuple(h if j==2 else cuts[x,y][site]-e for j,site in enumerate(ii[:12]))
        terms=tuple(zip(floors,caps))
        for j in (10,11):
            check(u[6][j] in ((1,2),(1,3)),'unexpected singleton response')
            if u[6][j][1]==3:direct[j]+=1
        L=first((ref,x),(v[6][0],v[6][2]),(terms[0],terms[2]))
        room=price[3]-residual(price[0],price[1],inherited,0)
        R=second((ref,y),u[6][4:],floors[4:],caps[4:],room)
        raw=replay(L,R,(u[6][1],u[6][3]),(terms[1],terms[3]),price)
        check([min(wide,t) for t in raw]==actual,('different physical extension',ref,index,actual,raw))
        # A diagnostic for follow-up choices. Incidences overlap. Only
        # report the mass, never subtract it from a bound.
        amount=actual[-1]*money[e]
        for side,graph in enumerate(price[:2]):
            for site in unpriced(graph):exposure[side,site]+=amount
    for f in (first,second,whole_scores,residual,overlap,replay,eligible):f.cache_clear()
    if screen:print('d6 first 1000 incident sites',screen.most_common(12),flush=True)
    print(*ref,'independent extensions',len(group),'ambiguous',direct[10],direct[11],
          round(monotonic()-start,1),'seconds',flush=True)
    return direct


def audit(p,infos,groups,out,engine,all_rows=True):
    check_sums(p,groups,out)
    singletons(infos,groups)
    if not all_rows:return
    data=load_data(p,infos,groups,out)
    check_projections(infos,groups,out,data[1])
    print('d6 right marginals verified against three separate profiles',flush=True)
    records_=details(out)
    ambiguous=Counter()
    exposure=Counter()
    for ref in MENUS:
        ambiguous+=verify_menu(p,ref,infos[ref],groups[ref],records_,data,exposure)
    check(ambiguous=={10:40,11:142770},'different singleton coverage')
    check(next(records_,None) is None,'unaccounted price')
    print('d6 weighted unpriced crossing incidences by side and site',exposure.most_common(12),flush=True)
    del data
    profile(engine,infos,groups,out,*PROFILES[-1],reverse=True)
