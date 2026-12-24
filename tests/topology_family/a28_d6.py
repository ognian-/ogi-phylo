"""Reprice box 126 on the pinned A27 witness partition at score 853.

Each side sends a joint distribution on named refinements. A row is still
identified by both physical witnesses and the regional excess. Only a
fixed pure score response is shared across colored hierarchy keys.
"""
from collections import Counter
from functools import lru_cache
from hashlib import file_digest
from heapq import heappush, heapreplace

from a26_marked import ROOT, axes, check, divided, filename, key, read, table
from a26_marked_prices import bank, hierarchy
from a27_marked import LEFT, RIGHT, LIMITS, best, join, profiles, reduce_profile, separate, setup

MENUS = ((126,1),(126,3),(126,9))
EQUAL = 10000
WIDTH = 160000
BLOCKS = ((813,807,735,2205), RIGHT)
SITES = BLOCKS[0]+BLOCKS[1][:-1]


def sources(data):
    p=setup(data)
    p.a27=data/'larch3-A27-B27.vrbzyRru/d6'
    for line in (ROOT/'publication/A27-B27/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a27/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A27 premise')
    p.prior={key(r):int(r['joint']) for r in read(p.a27,'d6-ledgers.tsv')}
    p.costs={(key(r),int(r['extra'])):r for r in read(p.a27,'d6-receipts.tsv') if key(r) in MENUS}
    p.log={(key(r),int(r['left']),int(r['right']),int(r['extra'])):r
           for r in read(p.a27,'d6-budget.tsv')}
    check(len(p.log)==len(MENUS)*EQUAL and len(p.prior)==552,'A27 domain')
    return p


def weights(p,ref):
    k=min(p.meta[a] for a in p.aliases[ref])
    out=Counter()
    for a in p.aliases[ref]:
        for i,copies in enumerate(p.copies[a]):
            out[p.meta[a]-k+i]+=p.ways[a]*copies
    return out


def signature(nodes,colors):
    entries=[]
    for degree,tips,children in nodes:
        # Keep joint observations on each tip and nested grouping. Sorting
        # only removes sibling order, never the number of named children.
        entries.append((tuple(sorted(colors[i] for i in tips)),
                        tuple(sorted(entries[i] for i in children))))
    return entries[-1]


def fixed(engine,queries,caps,menus):
    """Reuse exact pure responses for this site list, in this order at these caps."""
    colors=list(zip(*queries,strict=True))
    aliases,unique={},{}
    for w,nodes in menus.items():
        name=signature(nodes,colors)
        aliases[w]=unique.setdefault(name,w)
    reps={w:menus[w] for w in unique.values()}
    response=profiles(engine,queries,caps,reps)
    return {w:response[rep] for w,rep in aliases.items()}


def charts(panel,ref):
    with (panel.a26/'charts'/filename(ref)).open() as source:
        for line in source:
            if line.startswith('summary '):break
            x,y,d,*limits=map(int,line.split())
            yield x,y,d,limits


def rank(panel,ref,engine):
    info=divided(panel,ref)
    _,_,ids,_,q,_,factors=info
    ii=axes(info,ref)
    queries=[q[i] for i in ii]
    sites=[ids[i] for i in ii]
    old=next(r for r in read(panel.a27,'d6-menus.tsv') if key(r)==ref)
    check(old['queries']==','.join(map(str,sites)),'changed A27 site order')
    pair=[[sites.index(s) for s in group] for group in (LEFT,RIGHT)]
    words=[set(),set()]
    for x,y,d,limits in charts(panel,ref):
        words[0].add(x)
        words[1].add(y)
    answers=[]
    for factor,ws,indices,caps in zip(factors,words,pair,LIMITS,strict=True):
        menus={w:hierarchy(factor,w)[0] for w in sorted(ws)}
        answers.append(fixed(engine,[queries[i] for i in indices],caps,menus))
    @lru_cache(maxsize=250000)
    def lookup(j,w,terms):
        return reduce_profile(answers[j][w],LIMITS[j],terms)
    # Rebuild every individual A27 port value before spending any new fee.
    # This preserves the regional sum even where its cap is an inequality.
    left,right=[bank(f,queries) for f in factors]
    money=weights(panel,ref)
    last=max(money)
    totals=Counter()
    heap=[]
    count=nrows=0
    for x,y,d,limits in charts(panel,ref):
        count+=1
        a,u=left(x)
        b,v=right(y)
        for e in range(min(d,last)+1):
            px,py,port=a,b,a*b
            caps=[t-e for t in limits]
            for l,r,cap in zip(u,v,caps,strict=True):
                both,lx,ry=separate(l,r,cap)
                port=min(port,both)
                px=min(px,lx)
                py=min(py,ry)
                if not port:break
            if not port:continue
            local=[]
            for j,(w,other) in enumerate(((x,v),(y,u))):
                terms=[]
                for i in pair[j]:
                    step,endpoint=best(other[i])
                    terms.append((caps[i]-step,endpoint))
                local.append(lookup(j,w,tuple(terms)))
            m,n=local
            if m is not None:px=min(px,sum(z[-1] for z in m))
            if n is not None:py=min(py,sum(z[-1] for z in n))
            port=min(port,px*py)
            if m is not None and n is not None:
                port=min(port,join(m,n,caps[pair[0][-1]]))
            totals[e]+=port
            if port and money[e]:
                nrows+=1
                item=(money[e]*port,x,y,e,port)
                if len(heap)<WIDTH:heappush(heap,item)
                elif item>heap[0]:heapreplace(heap,item)
    check(count==int(old['rows']),'incomplete A26 chart')
    for e in range(last+1):
        check(totals[e]==int(panel.costs[ref,e]['port']),'A27 port volume')
    heap.sort(reverse=True)
    for _,x,y,e,t in heap[:EQUAL]:
        check(t==int(panel.log[ref,x,y,e]['port']),'different A27 leaders')
    print(*ref,'charged ranks',nrows,len(heap),flush=True)
    return heap


# The right profile is complete. On the left retain the (813,735)
# marginal through seven and its refinement by 807 and 2205 below.
RUNS=(('left',0,BLOCKS[0],(4,4,5,4)),
      ('right',1,BLOCKS[1],(7,7,7,7)),
      ('pair',0,(813,735),(7,7)),
      ('dual',1,BLOCKS[1]+(807,),(8,8,8,8,8)))


def requests(infos,ranks,run):
    _,j,group,_=run
    index={}
    menus={}
    order={}
    for ref,info in infos.items():
        _,_,ids,_,q,_,factors=info
        colors=list(zip(*(q[ids.index(s)] for s in group),strict=True))
        for w in sorted({row[1+j] for row in ranks[ref]}):
            nodes=hierarchy(factors[j],w)[0]
            key_=signature(nodes,colors)
            i=index.setdefault(key_,len(index))
            order[ref,w]=i
            if i not in menus:
                packed=[sum(x<<(2*a) for a,x in enumerate(z)) for z in colors]
                menus[i]=[(degree,tuple(packed[t] for t in tips),children)
                          for degree,tips,children in nodes]
    queries=[[(v>>(2*i))&3 for v in range(4**len(group))] for i in range(len(group))]
    return order,menus,queries


def five(engine,menus):
    from subprocess import check_output
    lines=[]
    for nodes in menus.values():
        lines.append(str(len(nodes)))
        for d,tips,ch in nodes:
            lines.append(' '.join(map(str,(len(tips),len(ch),*tips,*ch))))
    raw=check_output([engine],input=('\n'.join(lines)+'\n').encode()).splitlines()
    out={}
    for i,line in zip(menus,raw,strict=True):
        n,*values=map(int,line.split())
        it=iter(values)
        out[i]=list(zip(it,it,it,strict=True))
        check(n==len(out[i]),'different right width')
    return out


def acquire(infos,ranks,run,engine,out):
    from time import monotonic
    name,_,_,caps=run
    order,menus,queries=requests(infos,ranks,run)
    start=monotonic()
    print(name,len(order),'words',len(menus),'distinct',flush=True)
    response=(five(engine.parent/'dual',menus) if name=='dual' else profiles(engine,queries,caps,menus))
    with (out/f'd6-{name}.txt').open('w') as stream:
        for i,row in response.items():
            print(i,len(row),*(v for cell in sorted(row) for v in cell),file=stream)
    print(name,sum(map(len,response.values())),'cells in',round(monotonic()-start,1),'s',flush=True)


def load_raw(out,name):
    with (out/f'd6-{name}.txt').open() as stream:
        for index,line in enumerate(stream):
            i,n,*values=map(int,line.split())
            check(i==index and len(values)==3*n,'wrong native response length')
            it=iter(values)
            yield tuple(zip(it,it,it,strict=True))


def unpack(row,caps):
    entries=[]
    seen=set()
    for u,s,w in row:
        check(w>0 and (u,s) not in seen and 0<=u<4**len(caps) and 0<=s<16**len(caps),'invalid cell')
        seen.add((u,s))
        cell=[]
        for j,h in enumerate(caps):
            a,b=(u>>(2*j))&3,(s>>(4*j))&15
            check(a and b<=h,'out-of-range response')
            cell.extend((a,b))
        entries.append((*cell,w))
    return entries


def bank_data(infos,ranks,out):
    groups=[]
    for run in RUNS:
        name,_,_,caps=run
        order,menus,_=requests(infos,ranks,run)
        values=[unpack(r,caps) for r in load_raw(out,name)]
        check(len(menus)==len(values),'response coverage')
        groups.append((order,values))
    (ix,L),(iy,R),(iz,P),(it,T)=groups
    # Subtract at fixed (mask,score) coordinates of the very same left
    # trees. A27's scalar minimum cannot be used for this subtraction.
    data=[{},{}]
    seen={}
    for (ref,x),i in ix.items():
        h=iz[ref,x]
        mass=hierarchy(infos[ref][-1][0],x)[1]
        if (i,h) not in seen:
            rest=Counter({r[:-1]:r[-1] for r in P[h]})
            for a,b,_,_,c,d,_,_,n in L[i]:
                rest[a,b,c,d]-=n
            check(min(rest.values(),default=0)>=0 and sum(row[-1] for row in P[h])<=mass,
                  'not a refinement of pair response')
            outside=[(*r,v) for r,v in rest.items() if v]
            seen[i,h]=P[h],L[i],outside
        data[0][ref,x]=seen[i,h]
    for (ref,y),i in iy.items():
        check(sum(row[-1] for row in R[i])==hierarchy(infos[ref][-1][1],y)[1],
              'missing right-hand response')
        full=T[it[ref,y]]
        margin=Counter()
        for row in full:
            margin[row[:8]]+=row[-1]
        check(margin=={r[:-1]:r[-1] for r in R[i]},'five-site projection changed')
        data[1][ref,y]=full
    return data


def allowances(a,b,ii,limit):
    from a26_marked_check import tau
    ac,af,ao,A,(l,r),_=a
    bc,bf,bo,B,(s,t),_=b
    miss=((l&t)|(r&s))&~(ao|bo)
    free=limit-ac-bc-miss.bit_count()
    floors=tuple(u+v+((miss>>j)&1) for u,v,j in zip(af,bf,ii,strict=True))
    def reserve(which):
        skip=miss|sum(1<<ii[j] for j in which)
        return free-sum(tau(tuple(e for e in g if not skip&e)) for g in (A,B))
    old,new,one=reserve((0,2,4,5,6)),reserve(range(7)),reserve((2,))
    check(0<=one<=old<=new,'invalid excess rooms')
    return floors,old,new,floors[2]+one


def terms(opposite,ii,floors,caps,indices):
    red,blue=opposite[4]
    def term(j):
        i=ii[j]
        soft=opposite[5][i]
        return floors[j]-soft, 1 if red>>i&1 else 2 if blue>>i&1 else 3, caps[j]-soft
    return tuple(map(term,indices))


def side_cache(left,right):
    """Group conditional contributions on each side.

    Always retain both shared masks and scores on the same refinement.
    An omitted left cell has a zero mask and records the least possible
    overflow score. Each returned entry carries its named count.
    """
    @lru_cache(maxsize=60000)
    def first(x,t):
        pair,full,outside=left[x]
        (f,u,h),(g,v,k),(p,m,n),(q,z,j)=t
        prev=Counter()
        inside=Counter()
        for a,b,c,d,w in pair:
            prev[max(0,b+(not a&u)-f)+max(0,d+(not c&m)-p)]+=w
        for a,b,i,l,c,d,r,s,w in full:
            B=b+(not a&u)
            D=d+(not c&m)
            G=l+(not i&v)
            if B<=h and D<=n and G<=k and s+(not r&z)<=j:
                inside[max(0,B-f)+max(0,D-p),max(0,G-g),r,s,i,l]+=w
        for a,b,c,d,w in outside:
            B=b+(not a&u)
            D=d+(not c&m)
            if B<=h and D<=n:
                # A nonzero 2205 mask means an actual four-site cell.
                # Otherwise either the recorded pair already overflowed
                # (s=0), or 807 or 2205 has score at least five (s=5).
                inside[max(0,B-f)+max(0,D-p),0,0,0 if b>4 or d>5 else 5,0,0]+=w
        return tuple(sorted(prev.items())),tuple((*key_,v) for key_,v in inside.items())
    @lru_cache(maxsize=60000)
    def second(y,t):
        (f,u,h),(g,v,k),(p,m,n),(q,z,j),(e,flag,bound)=t
        prev=Counter()
        valid=Counter()
        for a,b,i,l,c,d,r,s,o,t807,w in right[y]:
            B=b+(not a&u)
            D=d+(not c&m)
            G=l+(not i&v)
            fee=max(0,B-f)+max(0,D-p)+max(0,G-g)
            prev[fee]+=w
            if B<=h and D<=n and G<=k and s+(not r&z)<=j:
                projected=t807+(not o&flag)
                due=max(0,projected-e) if projected<=bound else -1
                valid[fee,r,s,max(0,s+(not r&z)-q),o,t807,due]+=w
        return tuple(sorted(prev.items())),tuple((*key_,v) for key_,v in valid.items())
    return first,second


@lru_cache(maxsize=150000)
def shared(left,right,old,new,floor,cap,f807,h807,J807,cap807):
    """Apply the old five-site fee, then the seven-site fee at one or two exact cuts."""
    local=edge=total=0
    for a,d,u,s,r,g,x in left:
        for b,v,t,least,o,h,due807,y in right:
            if a+b>old:continue
            if u:
                exact=s+t+(not u&v)
                if exact>cap:continue
                due=d+max(0,exact-floor)
            elif not s:
                due=least
            else:
                # Either 807 overflowed, with the right-only 2205 minimum,
                # or 2205 overflowed. Take the cheaper possible explanation.
                if h807<s and s+t>cap:continue
                due=min(least+max(0,s-f807) if h807>=s else new+1,
                        max(0,s+t-floor) if s+t<=cap else new+1)
            local+=x*y
            if a+b+due>new:continue
            edge+=x*y
            # Rejoin the same pair on 807 as well. This replaces the
            # provisional 807 fee, so neither shared site is charged twice.
            if due807<0:continue
            if u:
                other=g+h+(not r&o)
                if other>cap807:continue
                dual=max(0,other-J807)+max(0,exact-floor)
            elif not s:
                dual=least+due807
            else:
                dual=min(least+max(0,s+h-J807) if s+h<=cap807 else new+1,
                         due807+max(0,s+t-floor) if s+t<=cap else new+1)
            if a+b+dual<=new:total+=x*y
    return local,edge,total


def row_price(ref,x,y,extra,port,caps,ii,limit,sides,lookups):
    """Replicate A27's depth-five policy before using the enlarged panels."""
    a,b=sides[0][x],sides[1][y]
    floors,old,new,h=allowances(a,b,ii,limit-extra)
    cuts=tuple(h if i==2 else cap-extra for i,cap in enumerate(caps))
    lt=terms(b,ii,floors,cuts,(0,1,2,3))
    rt=terms(a,ii,floors,cuts,(4,5,6,3,1))
    l,L=lookups[0]((ref,x),lt)
    r,R=lookups[1]((ref,y),rt)
    focus=(lt[0],lt[2])+rt[:3]
    solo=wide=port
    if all(f+old<=5 for f,v,c in focus):
        solo=min(port,sum(w for a,w in l if a<=old)*sum(w for b,w in r if b<=old))
        wide=min(port,sum(u*v for a,u in l for b,v in r if a+b<=old))
    # The left two-site marginal covers all possible winners if either
    # the axis cap or residual fee limits each score to seven.
    ok=int(all(min(f+old,c)<=7 for f,v,c in (lt[0],lt[2])))
    if ok:
        local,edge,joint=shared(L,R,old,new,floors[3],cuts[3],lt[1][0],lt[1][2],
                                floors[1],cuts[1])
        local,edge,joint=min(wide,local),min(wide,edge),min(wide,joint)
    else:
        local=edge=joint=wide
    return old,new,h,ok,solo,wide,local,edge,joint


STAGES='previous panel depth coverage both wide local edge joint'
DETAIL='box class rank left right extra port old_room room cap735 supported wide local edge joint'


def stages(rank,port,wide,local,edge,joint):
    old=wide if rank<=EQUAL else port
    return (old,local if rank<=EQUAL else old,edge if rank<=EQUAL else old,
            wide if rank<=2*EQUAL else old,
            edge if rank<=EQUAL else wide if rank<=2*EQUAL else old,
            wide,local,edge,joint)


def selected_caps(panel,ref,info,rows):
    sites=[info[2][i] for i in axes(info,ref)]
    slots=[sites.index(i) if i!=735 else None for i in SITES]
    wants={(x,y) for _,x,y,e,t in rows}
    result={}
    for x,y,d,caps in charts(panel,ref):
        if (x,y) in wants:
            check((x,y) not in result,'duplicate witness pair')
            result[x,y]=tuple(caps[i] if i is not None else -1 for i in slots)
    check(result.keys()==wants,'unidentified witness pair')
    return result


def detail(panel,infos,ranks,out):
    from a27_marked_budget import local_floor
    from time import monotonic
    start=monotonic()
    left,right=bank_data(infos,ranks,out)
    print('profiles loaded',round(monotonic()-start,1),flush=True)
    for ref,info in infos.items():
        rows=ranks[ref]
        n,k,ids,h,q,forces,factors=info
        ii=tuple(ids.index(s) for s in SITES)
        caps=selected_caps(panel,ref,info,rows)
        sides=[]
        for j,factor in enumerate(factors):
            words={item[1+j] for item in rows}
            sides.append({w:local_floor(factor,w,q,forces,ii) for w in sorted(words)})
        print(*ref,'floors ready',round(monotonic()-start,1),flush=True)
        searches=side_cache(left,right)
        for i,(_,x,y,e,t) in enumerate(rows,1):
            a,b,c,ok,solo,wide,local,edge,joint=row_price(ref,x,y,e,t,caps[x,y],ii,2*len(q)-k,sides,searches)
            if i<=EQUAL:
                prior=panel.log[ref,x,y,e]
                check((t,a,solo,wide)==tuple(int(prior[k]) for k in ('port','room','local','joint')),
                      'different A27 payment')
            check(0<=joint<=edge<=local<=wide<=t,'inverted response')
            yield (*ref,i,x,y,e,t,a,b,c,ok,wide,local,edge,joint)
        for search in searches:search.cache_clear()
        shared.cache_clear()
        print(*ref,'repriced',len(rows),round(monotonic()-start,1),flush=True)


def report(panel,infos,ranks,out):
    sums={}
    for ref,e in panel.costs:
        sums[ref,e]=[int(panel.costs[ref,e]['port'])]*(1+len(STAGES.split()))
    stats=Counter()
    with (out/'d6-rows.tsv').open('w') as stream:
        print(*DETAIL.split(),sep='\t',file=stream)
        for row in detail(panel,infos,ranks,out):
            print(*row,sep='\t',file=stream)
            b,c,i,x,y,e,port,old,room,h,ok,wide,local,edge,joint=row
            amounts=stages(i,port,wide,local,edge,joint)
            items=sums[(b,c),e]
            items[0]-=port
            for j,z in enumerate(amounts,1):
                items[j]+=z-port
            bins='priced' if i<=EQUAL else 'next' if i<=2*EQUAL else 'rest'
            for j,value in enumerate((1,ok,wide<port,local<wide,edge<local,joint<edge,joint==0)):
                stats[c,bins,j]+=value
    table(out/'d6-sweep.tsv','box class ranks rows supported wide_gain local_gain edge_gain joint_gain zero',
          [(b,c,z,*(stats[c,z,i] for i in range(7))) for b,c in MENUS for z in ('priced','next','rest')])
    ledger=[]
    for a,previous in sorted(panel.prior.items()):
        ref=panel.refs[a]
        values=[previous]*len(STAGES.split())
        if ref in MENUS:
            k=infos[ref][1]
            price=[0]*len(values)
            for i,copies in enumerate(panel.copies[a]):
                for h,v in enumerate(sums[ref,panel.meta[a]-k+i][1:]):
                    price[h]+=panel.ways[a]*copies*v
            check(price[0]==previous,'prior class cap changed')
            values=list(map(min,values,price))
        ledger.append((*a,*values))
    for label,values in sums.items():
        check(min(values)>=0 and values[1]==int(panel.costs[label]['joint']),'regional price mismatch')
    table(out/'d6-receipts.tsv','box class k extra untouched '+STAGES,
          [(*r,infos[r][1],e,*vals) for (r,e),vals in sorted(sums.items())])
    table(out/'d6-ledgers.tsv','box class '+STAGES,ledger)
    totals=[sum(t[i] for t in ledger) for i in range(2,len(ledger[0]))]
    table(out/'d6-final.tsv','classes improved zero '+STAGES,
          [(len(ledger),sum(r[-1]<r[2] for r in ledger),sum(not r[-1] for r in ledger),*totals)])
    print('d6 upper',totals[-1],flush=True)


def run(panel,engine,out):
    infos={r:divided(panel,r) for r in MENUS}
    ranks={r:rank(panel,r,engine) for r in MENUS}
    for task in RUNS:
        acquire(infos,ranks,task,engine,out)
    report(panel,infos,ranks,out)
