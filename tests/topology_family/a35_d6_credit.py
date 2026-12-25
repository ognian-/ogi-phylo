"""Pay a query shortfall out of a mandatory charge on a different site."""
from collections import Counter
from functools import lru_cache

from a26_marked import check,table,read,key
from a26_marked_prices import curve,hierarchy
from a31_d6 import RIGHT
from a32_d6 import cells
from a34_d6_right import SITES
from a35_d6 import LI,PANEL,contexts,columns
from a35_d6_wide import complete,cost


def candidates(out):
    for row in read(out,'d6-rows.tsv'):
        if int(row['star'])>=0 and int(row['combined'])and int(row['wide_miss']):
            yield (key(row),int(row['rank'])),row


def right_bank(p,source,needed):
    # The sparse complete response always refers to this precise word.
    answers={k:v for k,v in complete(source)if k in needed}
    old={t.rhs for t in needed.values()if t.extended<0}
    more={t.extended for t in needed.values()if t.extended>=0}
    with (p.a31/'d6-right.txt').open()as stream:
        first={i:cells(line)for i,line in enumerate(stream)if i in old}
    with (p.a34/'d6-wider.txt').open()as stream:
        second={i:cells(line)for i,line in enumerate(stream)if i in more}
    return answers,first,second


def replies(t,c,bank,infos):
    answers,first,second=bank
    if (t.r,t.y)in answers:
        index,observations=answers[t.r,t.y]
        for colors,n in observations:
            right=list(c.R[6])
            for j,color in zip(index,colors,strict=True):right[j]=color
            yield right,n
        return
    ordered=columns(infos[t.r])
    sites,entries=(RIGHT,first[t.rhs])if t.extended<0 else (SITES,second[t.extended])
    # Each alias has exactly the same tip colors on this side.
    axes=[(ordered.index(s),j)for j,s in enumerate(sites)]+[
          (ordered.index(s),j)for s,j in ((1842,6),(634,6),(2040,2))]
    for (m,h),n in entries.items():
        right=list(c.R[6])
        for j,k in axes:right[j]=4*(h>>(4*k)&15)+(m>>(2*k)&3)
        yield right,n


def stock(source):
    def responses():
        for label in ('focus','extra','extension'):
            with (source/f'd6-{label}.txt').open()as stream:yield from stream
    queries=read(source,'d6-queries.tsv')
    left=[Counter()for q in queries]
    for line,z in zip(responses(),read(source,'d6-products.tsv'),strict=True):
        i=int(z['profile'])
        v=int(z['copies'])
        for a,n in cells(line).items():left[i][a]+=n*v
    for q,h in zip(queries,left,strict=True):
        check(sum(h.values())==int(q['priced']),'wrong retained profile')
    return queries,left


def evaluate(p,infos,quotes,source,target,replay):
    selected=dict(candidates(source))
    work=[t for t in quotes if (t.r,t.i)in selected]
    check(len(work)==len(selected),'missing signed candidate')
    bank=right_bank(p,source,{(t.r,t.y):t for t in work})
    queries,left=stock(source)

    @lru_cache(maxsize=None)
    def states(r,x):
        info=infos[r]
        h,v=hierarchy(info[-1][0],x)
        result=[]
        for s in PANEL:
            raw=curve(h,info[4][info[2].index(s)])
            check(sum(n for m,c,n in raw)==v,'incomplete single-site profile')
            result.append(tuple(4*c+m for m,c,n in raw))
        return result

    @lru_cache(maxsize=None)
    def affordable(i,req,free):
        passed=0
        if replay:
            demand=Counter()
            for (m,h),n in left[i].items():
                value=0
                for j,(r,a)in enumerate(req):
                    join=min(int(not r&k)+int(not(m>>(2*j))&k)for k in (1,2))
                    value+=max(0,(h>>(4*j)&15)+join-a)
                    if value>free:break
                if value<=free:demand[value]+=n
            return sum(demand.values())
        for (m,h),n in left[i].items():
            due=0
            for j,(r,a)in enumerate(req):
                due+=max(0,(h>>(4*j)&15)+int(not(m>>(2*j))&r)-a)
                if due>free:break
            else:passed+=n
        return passed

    rows=[]
    for t,c in zip(work,contexts(infos,work,replay),strict=True):
        old=selected[t.r,t.i]
        i=int(old['star'])
        q=queries[i]
        cap=tuple(map(int,q['allowances']))
        opp=tuple(map(int,q['opposite']))
        room=int(q['room'])
        hist=Counter()
        volume=0
        for right,n in replies(t,c,bank,infos):
            volume+=n
            free=t.room-sum(cost(c.L[6][j],z,c.fees[j],replay)for j,z in enumerate(right)
                            if j not in LI)
            if free>=0:
                req=tuple((right[j]&3,c.fees[j]-right[j]//4)for j in LI)
                hist[req,free]+=n
        check(volume==c.R[-1],'wrong opposite volume')
        need=[]
        faulty=analytic=uncovered=0
        deficit=release=0
        for (req,free),n in hist.items():
            short=[]
            signed=[]
            actual=[]
            minima=[]
            for j,((mask,a),o,b,raw)in enumerate(zip(req,opp,cap,states(t.r,t.x),strict=True)):
                diff=a+int(bool(mask&~o))-b
                floor=cost(c.L[6][LI[j]],mask,a,replay)
                minima.append(floor)
                short.append(max(0,diff))
                signed.append(max(diff,-floor))
                values=[(cost(y,mask,a,replay),cost(y,o,b,replay))for y in raw]
                actual.append(max(v-u for u,v in values))
                check(min(u for u,v in values)==floor and actual[-1]<=signed[-1],
                      'invalid allowance transfer')
            if free<sum(minima):continue
            if free+sum(short)>room:
                faulty+=1
                for j,s in enumerate(short):
                    if s:deficit|=1<<j
                    if signed[j]<0:release|=1<<j
            if free+sum(signed)>room:analytic+=1
            if free+sum(actual)>room:uncovered+=1
            need.append((req,free,n))
        previous=int(old['combined'])
        new=previous
        if not uncovered:
            new=min(previous,sum(n*affordable(i,r,f)for r,f,n in need))
        result=previous if analytic else new
        rows.append((*t.r,t.i,t.x,t.y,t.e,i,t.measured,t.rhs,int(old['all']),len(need),
                     faulty,analytic,uncovered,deficit,release,previous,result,new,t.weight))
    table(target/'d6-credit.tsv','box class rank left right extra star measured_key rhs complete '
          'cells unsigned signed exact deficits credits previous transfer joint multiplier',rows)
    print('d6 allowance',replay,len(work),affordable.cache_info(),sum(t[-2]<t[-4]for t in rows),
          sum((t[-4]-t[-2])*t[-1]for t in rows),flush=True)
