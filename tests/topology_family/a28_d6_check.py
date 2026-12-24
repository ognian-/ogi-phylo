"""Reconcile 480,000 substitutions, their licensed fees and the named ledgers."""
from collections import Counter
from functools import lru_cache
from itertools import product

from a15_marked_oracle import trees
from a26_marked import axes, check, divided, key, read
from a26_marked_check import rebuild, network, tau
from a26_marked_prices import bank, curve, hierarchy
from a27_marked import LEFT, RIGHT, LIMITS, best, block, join, pack, profiles, separate
from a27_marked_check import sankoff
from a28_d6 import (DETAIL, EQUAL, MENUS, RUNS, SITES, STAGES, WIDTH,
                     bank_data, charts, five, row_price, side_cache, weights)


def records(p,out):
    groups={r:[] for r in MENUS}
    money={r:weights(p,r) for r in MENUS}
    with (out/'d6-rows.tsv').open() as stream:
        check(stream.readline().split()==DETAIL.split(),'row schema')
        for line in stream:
            b,c,i,x,y,e,t,a,d,h,ok,w,l,z,q=map(int,line.split())
            r=b,c
            check(r in groups and i==len(groups[r])+1 and 0<=q<=z<=l<=w<=t and t>0,'wrong row')
            groups[r].append((t*money[r][e],x,y,e,t,a,d,h,ok,w,l,z,q))
    for ref,rows in groups.items():
        check(len(rows)==WIDTH==len({r[1:4] for r in rows}),'missing or repeated row')
        check(all(x[0]>0 and x[:4]>y[:4] for x,y in zip(rows,rows[1:])),'incorrect rank')
    return groups


def reconcile(p,groups,out):
    fields=STAGES.split()
    volume=Counter()
    census=Counter()
    for ref,rows in groups.items():
        for i,(_,x,y,e,t,a,d,h,ok,w,l,z,q) in enumerate(rows):
            head=i<EQUAL
            match=i<2*EQUAL
            word=ref,x,y,e
            check((word in p.log)==head,'unknown A27 rank')
            prev=int(p.log[word]['joint']) if head else t
            if head:
                check((t,a,w)==(int(p.log[word]['port']),int(p.log[word]['room']),prev),'A27 price')
            vals=prev,l if head else prev,z if head else prev,w if match else prev,(
                z if head else w if match else t),w,l,z,q
            volume[ref,e,'seen']+=t
            for field,value in zip(fields,vals,strict=True):
                volume[ref,e,field]+=value
            label='priced' if head else 'next' if match else 'rest'
            for j,value in enumerate((1,ok,w<t,l<w,z<l,q<z,q==0)):
                census[ref,label,j]+=value
    sweep=read(out,'d6-sweep.tsv')
    check(len(sweep)==9 and {(key(r),r['ranks']) for r in sweep}==
          set(product(MENUS,('priced','next','rest'))),'missing comparison')
    for r in sweep:
        check(list(map(int,list(r.values())[3:]))==[census[key(r),r['ranks'],i] for i in range(7)],
              'wrong comparison')
    expected=Counter()
    seen=set()
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        k,e=int(r['k']),int(r['extra'])
        prior=p.costs[ref,e]
        check((ref,e) not in seen and k==int(prior['k']),'misplaced allowance')
        seen.add((ref,e))
        rest=int(r['untouched'])
        check(rest>=0 and rest+volume[ref,e,'seen']==int(prior['port']),'lost row mass')
        check(r['previous']==prior['joint'],'prior price was changed')
        for field in fields:
            amount=rest+volume[ref,e,field]
            check(int(r[field])==amount,'wrong regional volume')
            for alias in p.aliases[ref]:
                offset=k+e-p.meta[alias]
                if 0<=offset<len(p.copies[alias]):
                    expected[alias,field]+=p.ways[alias]*p.copies[alias][offset]*amount
    check(seen==p.costs.keys(),'missing regional receipt')
    ledger=read(out,'d6-ledgers.tsv')
    check(len(ledger)==len(p.prior) and set(map(key,ledger))==p.prior.keys(),'changed class list')
    totals=Counter()
    for row in ledger:
        a=key(row)
        for field in fields:
            v=p.prior[a]
            if p.refs[a] in MENUS:v=min(v,expected[a,field])
            check(int(row[field])==v,'wrong named class total')
            totals[field]+=v
        totals['zero']+=int(row['joint'])==0
        totals['improved']+=int(row['joint'])<p.prior[a]
        totals['classes']+=1
    final,=read(out,'d6-final.tsv')
    check(totals=={k:int(v) for k,v in final.items()},'incorrect d6 cap')


def geometry(factor,word,q,ii):
    links,demand=rebuild(factor,word,q)
    soft,edges=network(links,factor[0],q)
    base=tuple(map(max,soft,demand))
    charged=sum(1<<j for j,(f,s) in enumerate(zip(base,soft)) if f>s)
    nodes,_=hierarchy(factor,word)
    # Derive the minimum and attainable root colors separately at each
    # coordinate from the exact single-site count recurrence.
    red=blue=0
    opts=[]
    for j,col in enumerate(q):
        cells=curve(nodes,col)
        value=min(t for u,t,n in cells)
        check(value==soft[j],'tree floor differs from optimum')
        mask=0
        for u,t,n in cells:
            if t==value:mask|=u
        if mask==1:red|=1<<j
        if mask==2:blue|=1<<j
        opts.append((value,mask))
    return (sum(base),tuple(base[j] for j in ii),red,blue,charged,
            tuple(sorted(e for e in edges if not e&charged)),tuple(opts[j] for j in ii))


def bill(A,B,ii,limit):
    a,f,r,b,u,E,aa=A
    c,g,s,d,v,F,bb=B
    taken=((r&d)|(b&s))&~(u|v)
    reserve=limit-a-c-taken.bit_count()
    def left_after(mask):
        return reserve-tau(tuple(e for e in E if not e&mask))-tau(tuple(e for e in F if not e&mask))
    values=tuple(x+y+((taken>>j)&1) for x,y,j in zip(f,g,ii))
    pair=taken|(1<<ii[2])
    old=pair|sum(1<<ii[j] for j in (0,4,5,6))
    all_=old|(1<<ii[1])|(1<<ii[3])
    return values,left_after(old),left_after(all_),values[2]+left_after(pair)


def whole(cell,other):
    m,s=cell
    t,n=other
    return s+t+(not m&n)


def audit_sides(data):
    L,R=data
    @lru_cache(maxsize=60000)
    def left(x,op,terms):
        pair,full,outside=L[x]
        status=Counter()
        plain=Counter()
        for u,s,v,t,n in pair:
            a=whole((u,s),op[0])
            b=whole((v,t),op[2])
            plain[max(0,a-terms[0][0])+max(0,b-terms[2][0])]+=n
        for u,s,m,r,v,t,w,z,n in full:
            responses=((u,s),(m,r),(v,t),(w,z))
            values=[whole(cell,opp) for cell,opp in zip(responses,op)]
            if any(val>bound for val,(fee,bound) in zip(values,terms)):continue
            add=[max(0,val-fee) for val,(fee,bound) in zip(values,terms)]
            status[add[0]+add[2],m,r,w,z,add[1]]+=n
        for u,s,v,t,n in outside:
            a=whole((u,s),op[0])
            b=whole((v,t),op[2])
            if a<=terms[0][1] and b<=terms[2][1]:
                cost=max(0,a-terms[0][0])+max(0,b-terms[2][0])
                # A missing full cell must have failed some score cap.
                flag=-1 if s<=4 and t<=5 else 0
                status[cost,flag,0,0,0,0]+=n
        return tuple(plain.items()),tuple(status.items())
    @lru_cache(maxsize=60000)
    def right(y,op,terms):
        status=Counter()
        plain=Counter()
        for u,s,m,r,v,t,w,z,a,b,n in R[y]:
            responses=((u,s),(m,r),(v,t),(w,z),(a,b))
            values=[whole(cell,opp) for cell,opp in zip(responses,op)]
            extra=[max(0,val-fee) for val,(fee,bound) in zip(values,terms)]
            cost=sum(extra[:3])
            plain[cost]+=n
            if all(val<=bound for val,(fee,bound) in zip(values[:4],terms)):
                other=extra[4] if values[4]<=terms[4][1] else -1
                status[cost,a,b,w,z,extra[3],other]+=n
        return tuple(plain.items()),tuple(status.items())
    return left,right


def independent(a,b,ii,limit,axes_costs,x,y,prior,lookup):
    pay,old,new,h=bill(a,b,ii,limit)
    caps=axes_costs[:2]+(h,)+axes_costs[3:]
    terms=tuple(zip(pay,caps))
    right=(4,5,6,3,1)
    U,V=a[-1],b[-1]
    lp,L=lookup[0](x,V[:4],terms[:4])
    rp,R=lookup[1](y,tuple(U[j] for j in right),tuple(terms[j] for j in right))
    thresholds=[pay[j]+old-opp[j][0] for j,opp in ((0,V),(2,V),(4,U),(5,U),(6,U))]
    base=prior
    if max(thresholds)<=5:
        base=min(prior,sum(m*n for i,m in lp for j,n in rp if i+j<=old))
    if any(min(pay[j]+old,caps[j])-V[j][0]>7 for j in (0,2)):
        return old,new,h,0,base,base,base,base
    fee,port=pay[1],pay[3]
    H,C=caps[1],caps[3]
    lower=5+V[1][0]
    local=edge=final=0
    for (i,p,r,k,t,g),m in L:
        for (j,u,s,v,z,partial,other),n in R:
            spent=i+j
            if spent>old:continue
            if p>0:
                value=t+z+(not k&v)
                if value>C:continue
                crossing=max(0,value-port)
                one=g+crossing
                extra=r+s+(not p&u)
                both=max(0,extra-fee)+crossing if extra<=H else None
            elif p==0:
                one=partial
                both=partial+other
            else:
                # Enumerate feasible overflow explanations independently.
                single=[]
                two=[]
                if lower<=H:single.append(max(0,lower-fee)+partial)
                if 5+s<=H:two.append(max(0,5+s-fee)+partial)
                if 5+z<=C:
                    single.append(max(0,5+z-port))
                    two.append(max(0,5+z-port)+other)
                if not single:continue
                one=min(single)
                both=min(two,default=None)
            local+=m*n
            if spent+one<=new:
                edge+=m*n
                if other>=0 and both is not None and spent+both<=new:final+=m*n
    return old,new,h,1,base,min(base,local),min(base,edge),min(base,final)


def verify_menu(p,ref,info,rows,data,engine):
    from time import monotonic
    start=monotonic()
    _,k,ids,_,q,forces,factors=info
    ii=[ids.index(s) for s in SITES]
    for j,opp in ((0,1),(2,1),(4,0),(5,0),(6,0)):
        tips=factors[opp][0]
        colors={v for i,v in enumerate(q[ii[j]]) if tips>>i&1}
        check(len(colors-{3})==1,'unexpected mixed opposite side')
    orig=axes(info,ref)
    queries=[q[i] for i in orig]
    wanted={(r[1],r[2]) for r in rows}
    physical={}
    for x,y,d,caps in charts(p,ref):
        if (x,y) in wanted:
            check((x,y) not in physical,'duplicate chart pair')
            physical[x,y]=(d,caps)
    check(wanted==physical.keys(),'absent chart row')
    numbers=[{r[1+j] for r in rows} for j in range(2)]
    charges=[{w:geometry(f,w,q,ii) for w in sorted(ws)} for f,ws in zip(factors,numbers)]
    print(*ref,'independent witness geometries',round(monotonic()-start,1),flush=True)
    # Recreate each previous port count with the original named word and
    # raw responses. No use of today's colored grouping or today's fees.
    jobs=[]
    single=[]
    for f,ws,sites,caps in zip(factors,numbers,(LEFT,RIGHT),LIMITS):
        loc=[orig.index(ids.index(s)) for s in sites]
        jobs.append((loc,block(engine,f,ws,queries,loc,caps)))
        single.append(bank(f,queries))
    at=[orig.index(i) if i in orig else -1 for i in ii]
    lookup=audit_sides(data)
    for rank,(_,x,y,e,t,*answer) in enumerate(rows,1):
        d,first=physical[x,y]
        check(0<=e<=d,'unlicensed excess')
        caps=[h-e for h in first]
        limits=tuple(caps[j] if j>=0 else None for j in at)
        actual=independent(charges[0][x],charges[1][y],ii,2*len(q)-k-e,limits,
                           (ref,x),(ref,y),t,lookup)
        check(tuple(answer)==actual,('d6 response differs',ref,rank,answer,actual))
        if rank<=EQUAL:continue  # exact previous value pinned directly in A27
        (_,u),(_,v)=single[0](x),single[1](y)
        same,left,right=map(list,zip(*(separate(a,b,h) for a,b,h in zip(u,v,caps))))
        blocks=[]
        for (indexes,job),word,opp,tests in zip(jobs,(x,y),(v,u),(left,right)):
            req=tuple((caps[i]-best(opp[i])[0],best(opp[i])[1]) for i in indexes)
            result=job(word,req)
            if result is not None:tests.append(sum(n for m,s,n in result))
            blocks.append(result)
        if all(z is not None for z in blocks):same.append(join(*blocks,limits[3]))
        check(t==min(min(same),min(left)*min(right)),'incorrect extra row cap')
    for loc,job in jobs:job.cache_clear()
    for fun in (*single,*lookup):fun.cache_clear()
    print(*ref,'independent fees and port receipts',len(rows),round(monotonic()-start,1),flush=True)


def collisions(info):
    """Two genuine A27 words cannot share the extended response."""
    from a28_d6 import signature
    _,_,ids,_,q,_,factors=info
    cases=((0,(536872084,536875156),LEFT,735,1,(0,47874908622967150725000)),
           (1,(7765300871185,7765300871188),RIGHT[:-1],2205,2,(280665,76545)))
    for j,words,old,extra,score,expected in cases:
        nodes=[hierarchy(factors[j],w)[0] for w in words]
        def distinguish(sites):
            colors=list(zip(*(q[ids.index(s)] for s in sites),strict=True))
            return len({signature(h,colors) for h in nodes})
        check(distinguish(old)==1 and distinguish(old+(extra,))==2,'unsafe site restriction')
        actual=tuple(sum(n for m,t,n in curve(h,q[ids.index(extra)]) if m==1 and t==score)
                     for h in nodes)
        check(actual==expected,'missing response counterexample')


def audit(p,out,engine):
    groups=records(p,out)
    reconcile(p,groups,out)
    print('d6 ledger totals independently verified',flush=True)
    infos={r:divided(p,r) for r in MENUS}
    collisions(infos[126,1])
    data=bank_data(infos,groups,out)
    for r in MENUS:
        verify_menu(p,r,infos[r],groups[r],data,engine)


def literal(engine):
    """Check all named trees on two small sides, including compulsory cherries.

    Replacing five leaves by five cherries can overflow either shared site's
    left score range. The lower-dimensional bucket must then survive until
    the incident costs rule out every possible explanation.
    """
    from a15_marked_oracle import f
    from a28_d6 import unpack
    source=('112212222','221231121','121232223','321122312','111111212','222221223','111111221')
    counts=Counter()
    for overflow in ((),(1,),(3,),(1,3),(0,)):
        # Seven positions in SITES order. Sites 807 and 2205 are mixed
        # on both sides. Remaining sites have constant opposite minima.
        n=10 if overflow else 5
        required={3<<(2*i):0 for i in range(5)} if overflow else {}
        q=[]
        for j,s in enumerate(source):
            prefix=('12'*5 if j in overflow else ''.join(c+c for c in s[:5])) if overflow else s[:5]
            q.append(tuple(map(int,prefix+s[5:])))
        def expand(t):
            if isinstance(t,int):
                i=2*(t.bit_length()-1)
                return (1<<i,2<<i)
            return expand(t[0]),expand(t[1])
        menus=([expand(t) if overflow else t for t in trees(31)],trees(15<<n))
        nodes,mass=hierarchy(((1<<n)-1,required,()),0)
        check(mass==len(menus[0]),'wrong literal tree count')
        costs=[[tuple(sankoff(t,col) for col in q) for t in menu] for menu in menus]
        def messages(group,which,caps):
            expected=Counter()
            for vector in costs[which]:
                ordered=[vector[j] for j in group]
                fees=[min(v) for v in ordered]
                if any(c>cap for c,cap in zip(fees,caps)):continue
                roots=[int(a<=b)+2*int(b<=a) for a,b in ordered]
                expected[pack(roots,2),pack(fees,4)]+=1
            if which:
                tips=tuple(pack((q[i][t] for i in group),2) for t in range(n,n+4))
                measured=five(engine.parent/'dual',{0:[(4,tips,())]})[0]
            else:
                measured=profiles(engine,[q[i] for i in group],caps,{0:nodes})[0]
            check(sorted(measured)==sorted((*k,v) for k,v in expected.items()),'literal root masks')
            return unpack(measured,caps)
        full=messages((0,1,2,3),0,RUNS[0][-1])
        pair=messages((0,2),0,RUNS[2][-1])
        right=messages((4,5,6,3,1),1,RUNS[3][-1])
        check((not full)==bool(overflow),'literal overflow coverage')
        left=pair,full,pair if overflow else []
        searches=side_cache({(0,0):left},{(0,0):right})
        def side(menu):
            soft=[]
            red=blue=0
            for i,cell in enumerate(zip(*menu)):
                a,b=map(min,zip(*cell))
                soft.append(min(a,b))
                red|=(a<b)<<i
                blue|=(a>b)<<i
            return {0:(sum(soft),soft,0,(),(red,blue),soft)}
        factors=[side(menu) for menu in costs]
        hist=Counter()
        for u,v in product(*costs):
            actual=tuple(min(a[i]+b[j]+(i!=j) for i in (0,1) for j in (0,1))
                         for a,b in zip(u,v))
            hist[actual]+=1
        counts['pairs']+=sum(hist.values())
        floors=tuple(map(min,zip(*hist)))
        for room in range(5):
            for slack in product((0,2),repeat=6):
                caps=[x+y for x,y in zip(floors,(*slack[:2],room,*slack[2:]))]
                wanted=sum(v for values,v in hist.items() if sum(values)<=sum(floors)+room and
                           all(x<=limit for x,limit in zip(values,caps)))
                *_,local,edge,total=row_price(0,0,0,0,sum(hist.values()),caps,range(7),
                                              sum(floors)+room,factors,searches)
                check(wanted<=total<=edge<=local<=sum(hist.values()),'false literal exclusion')
                if not overflow:
                    check(wanted==total,'wrong two-site charge')
                counts['budgets']+=1
                counts['nonempty']+=bool(wanted)
                counts['strict']+=total<edge
        prior=sum(hist.values())
        trial=row_price(0,0,0,0,prior,[20]*7,range(7),sum(floors)+10,factors,searches)
        check(trial[3]==0 and all(v==prior for v in trial[4:]),'unsupported fee lost prior mass')
        for fun in searches:fun.cache_clear()
    # Full 17-way multiplicity and score eight exercise the uncapped path.
    high=five(engine.parent/'dual',{0:[(17,tuple([341]*9+[682]*8),())]})[0]
    check(sum(v for u,s,v in high)==f(17) and max(s&15 for u,s,v in high)==8,'17-way maximum')
    check(counts['strict']>0 and counts['nonempty']>0,'unexercised literal test')
    print('d6 literal controls',dict(counts),flush=True)
