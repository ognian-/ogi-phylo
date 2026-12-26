"""Choose rooted triple tests for common damage. No edit labels in the first phase.

For the known tip case the original pair must agree off at most four
tips, for unknown damage off at most five. Force every feasible such
restriction by supplying a separating triple on each counterexample.
"""
from collections import Counter,defaultdict
from heapq import heapify,heappop,heappush
from itertools import combinations
from optimal import check
from u38_damage import FOREST,LEAVES,MASK,bits,sets,restrict,placements

PAIRS=tuple(combinations(range(len(FOREST)),2))
JOINS=[{a|b:min((v for v in tree if v&a and v&b),key=int.bit_count)
        for a,b in combinations(LEAVES,2)}for tree in FOREST]


def index():
    # Up to three queries on the same three leaves. Remove questions
    # with a constant answer on the five original names.
    pool=[]
    for a,b,c in combinations(LEAVES,3):
        for x,y,z in [(a,b,c),(a,c,b),(b,c,a)]:
            pattern=sum(1<<j for j,t in enumerate(JOINS) if not t[x|y]&z)
            if pattern not in (0,31):pool.append(((x,y,z),pattern))
    def mask(items):
        data=bytearray((len(pool)+7)//8)
        for j in items:data[j//8]|=1<<(j%8)
        return int.from_bytes(data,'little')
    by=defaultdict(list)
    for k,(q,code) in enumerate(pool):
        for v in q:by[v].append(k)
    touches={v:mask(ids)for v,ids in by.items()}
    difference={(i,j):mask(k for k,(_,a)in enumerate(pool) if ((a>>i)^(a>>j))&1)for i,j in PAIRS}
    return [q for q,_ in pool],touches,difference


def hit(edges,depth):
    all_hits=set()
    def f(j,mask,d):
        while j<len(edges) and mask&edges[j]:j+=1
        if j==len(edges):
            all_hits.add(mask)
        elif d:
            for v in bits(edges[j]):f(j+1,mask|v,d-1)
    f(0,0,depth)
    return {m for m in all_hits if all(s==m or s&m!=s for s in all_hits)}


def popular(choices,universe):
    # Bit-sliced exact incidence counts for all candidate tests.
    digits=[]
    for val in choices:
        for i,z in enumerate(digits):
            digits[i],val=z^val,z&val
            if not val:break
        if val:digits.append(val)
    best=universe
    for v in reversed(digits):
        if best&v:best&=v
    return (best&-best).bit_length()-1


def initial(depth,all_queries,entitled):
    pool,touches,difference=all_queries
    permitted={k:set(x for x in vs if x.bit_count()<=depth)for k,vs in entitled.items()}
    def issues(active):
        for k,v in difference.items():
            edges=[sum(pool[q])for q in active if v>>q&1]
            for z in sorted(hit(edges,depth)):
                if any(c&z==c for c in permitted[k]):continue
                allowed=v
                for u in bits(z):allowed&=~touches[u]
                check(allowed,'no unspoiled question')
                yield allowed
    active=[]
    while more:=list(issues(active)):
        chosen=popular(more,(1<<len(pool))-1)
        check(chosen not in active and 0<=chosen<len(pool),'stalled')
        active.append(chosen)
    for q in reversed(active[:]):
        v=[x for x in active if x!=q]
        if not any(issues(v)):active=v
    for k,v in difference.items():
        edges=[sum(pool[q])for q in active if v>>q&1]
        check(hit(edges,depth)==permitted[k],'lost physical agreement')
    return [pool[q]for q in active]


def lowest(x):
    return x&-x


def split(v,tree):
    kids=max((t for t in tree if t&v==t and t!=v),key=int.bit_count,default=lowest(v))
    return lowest(kids),lowest(v^kids)


def arrow(a,b,c):
    return (min(a,b),max(a,b),c)


def service(target,union,hidden,choices,forced):
    # At least two of the moved tips survive a known erasure. If they
    # cannot be a clade, one protected question eliminates every site.
    live=union^hidden
    leaves=list(bits(live))
    links=JOINS[target]
    wrong=[]
    for a,b in combinations(leaves,2):
        also=links[a|b]&~union
        if also:
            wrong.append((a,b,lowest(also)))
    if wrong:
        # A true clade crossing the moved set gives another test. Its
        # address may not contain any potentially damaged tip.
        wrong.extend((v,)for v in sorted(FOREST[target]) if not v&hidden and
                     v&live and live&~v and v&~live)
        choices[tuple(wrong)]+=1
        return False
    # The moved clade has a specified topology and a unique attachment
    # in the restricted tree. One query forces its own cherry, up to two
    # others force the opposite daughter and the edge above that daughter.
    t=restrict(FOREST[target],hidden)
    if len(leaves)==3:
        pair=next(live^x for x in leaves if live^x in t)
        forced.add((*bits(pair),live^pair))
    a=leaves[0]
    parent=min((v for v in t if v&live==live and v!=live),key=int.bit_count)
    neighbor=parent^live
    if neighbor.bit_count()>1:
        x,y=split(neighbor,t)
        forced.add(arrow(x,y,a))
    if parent!=MASK^hidden:
        above=min((v for v in t if v&parent==parent and v!=parent),key=int.bit_count)
        forced.add(arrow(a,lowest(neighbor),lowest(above^parent)))
    return True


def greedy(questions,choices):
    # Retain exact demands, first satisfying them with mandatory tests.
    by=defaultdict(list)
    left=Counter()
    for c,w in choices.items():
        if questions.isdisjoint(c):
            left[c]=w
            for q in c:by[q].append(c)
    totals={q:sum(left[k]for k in cases)for q,cases in by.items()}
    queue=[(-v,k)for k,v in totals.items()]
    heapify(queue)
    while left:
        v,q=heappop(queue)
        if totals[q]!=-v:continue
        questions.add(q)
        adjacent=set()
        for c in by[q]:
            if c in left:
                w=left.pop(c)
                for k in c:
                    totals[k]-=w
                    adjacent.add(k)
        for k in adjacent:
            if totals[k]:heappush(queue,(-totals[k],k))


def build(h,pool,eligibility):
    basis=initial(h+3,pool,eligibility)
    print('initial',h,len(basis),flush=True)
    tests=set(basis)
    clauses=Counter()

    for (i,j),cuts in eligibility.items():
        for union in sets(cuts,h):
            for a in combinations(bits(union),h):
                gone=sum(a)
                for source,target in ((i,j),(j,i)):
                    if service(target,union,gone,clauses,tests):
                        for moved,pair,e,new in placements(source,target,union,gone,Counter()):
                            if new in FOREST:continue
                            available=[v for v in new^FOREST[target]if not v&gone]
                            if available:
                                clauses[tuple((v,)for v in sorted(available))]+=1
    strict=len(tests)
    greedy(tests,clauses)
    later=sorted(q for q in tests.difference(basis) if len(q)==3)
    clades=[q[0]for q in tests if len(q)==1]
    panel=basis+later+sorted(clades)
    print('guard',h,strict,len(clauses),len(panel),len(clades),flush=True)
    return panel,dict(hidden=h,initial=len(basis),forced=strict-len(basis),
                      alternatives=len(tests)-strict-len(clades),clades=len(clades),size=len(panel))


def encode(h,panel):
    def mask(v):
        a=sum(1<<j for j,q in enumerate(LEAVES) if q&v)
        check(0<a and not v&~MASK,'bank support')
        return str(a&((1<<64)-1))+' '+str(a>>64)
    lines=[str(h)+' '+str(len(panel))]
    for q in panel:
        pair=(q,)if type(q)==int else q
        lines.append(' '.join([str(len(pair)),*map(mask,pair)]))
    for f in FOREST:lines.extend(map(mask,sorted(f)))
    return '\n'.join(lines)+'\n'
