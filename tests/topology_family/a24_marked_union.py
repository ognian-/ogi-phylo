"""Marked clades paying at most once per site and compulsory junction."""
from collections import defaultdict
from functools import cache
from itertools import product
from a15_marked import explanations
from a21_marked import check, f


def positions(mask):
    while mask:
        bit = mask&-mask
        yield bit.bit_length()-1
        mask ^= bit


def projected(parts,bans):
    """Orient every cut away from a junction's exterior."""
    blocked = {v:set() for v in parts}
    for side in bans:
        parent = min((v for v in parts if (v&side)==side),key=int.bit_count)
        slots = parts[parent]
        mask = sum(1<<j for j,s in enumerate(slots) if side&s)
        check(mask.bit_count()>=2 and sum(slots[j] for j in positions(mask))==side and
              side!=parent,'bad ban')
        blocked[parent].add(mask)
    return blocked


def gates(parts):
    root = max(parts)
    return {v:tuple((s.bit_length()-1 if s not in parts else None) for s in slots)+
              ((root.bit_length() if v==root else None),) for v,slots in parts.items()}


def binary(masks,cut):
    return tuple(1 if q&cut==q else 2 if not q&cut else 3 for q in masks)


def branch(parts,slots,blocked,site,masks,limit=3):
    """Identify a quotient having disjoint variable junctions."""
    best = None
    for cut in range(1,8):
        projection = binary(masks,cut)
        conditions = {}
        active = []
        for v,ids in slots.items():
            direct = tuple(projection[i] if i is not None else 3 for i in ids)
            a,b = direct.count(1),direct.count(2)
            if not min(a,b): continue
            active.append(v)
            if min(a,b)<2 or direct.count(3)>limit:continue
            n = len(direct)-1
            base = sum(1<<j for j,u in enumerate(direct) if u==1)
            wild = [1<<j for j,u in enumerate(direct) if u==3]
            grants = set()
            for chosen in product((False,True),repeat=len(wild)):
                side = base+sum(j for j,take in zip(wild,chosen) if take)
                if side>>n:side ^= (2<<n)-1
                if side not in blocked[v]:grants.add(side)
            conditions[v] = tuple(sorted(grants))
        if len(active)<2:continue
        gain = len(active)-2+len(conditions)
        priority = (gain,-sum(map(len,conditions.values())),-cut)
        if gain>0 and (best is None or priority>best[0]):
            best = (priority,cut,tuple(active),conditions)
    return best


def make(parts,columns,bans,extended=True):
    slots = gates(parts)
    blocked = projected(parts,bans)
    labels = {v:defaultdict(set) for v in parts}
    proofs = {}
    for site,masks in sorted(columns.items()):
        edges,_ = explanations(masks,parts,bans)
        check(edges is not None,'uncharged site')
        for v,s in edges:
            n = len(parts[v])
            if s>>n:s ^= (2<<n)-1
            check(2<=s.bit_count()<n and s not in blocked[v],'bad saving event')
            labels[v][s].add(site)
        if extended and len(parts)>1 and not edges:
            witness = branch(parts,slots,blocked,site,masks)
            if witness is None:continue
            (gain,_,_),cut,active,tests = witness
            proofs[site] = gain,cut,active,tests
            for v,alternatives in tests.items():
                for x in alternatives: labels[v][x].add(site)
    return blocked,labels,proofs


def rules(n,blocked,labels,used=frozenset()):
    bits = {}
    row = {s:0 for s in blocked}
    for s,sites in sorted(labels.items()):
        active = set(sites)-used
        if not active:continue
        check(s not in row,'grant blocked')
        row[s] = sum(bits.setdefault(j,1<<len(bits)) for j in sorted(active))
    return n,tuple(sorted(row.items()))


def distribution(n,terms,reverse=False,cap=3000000,shifted=True):
    """Return all exact OR credits, using a labelled-forest recurrence."""
    sides = [s for s,q in terms]
    labels = [q for s,q in terms]
    radix = f(n).bit_length()
    includes = [sum(1<<i for i,t in enumerate(sides) if s!=t and s&t==t) for s in sides]
    meets = [sum(1<<i for i,t in enumerate(sides) if s&t) for s in sides]
    ports = [sum(1<<i for i,s in enumerate(sides) if s>>j&1) for j in range(n)]
    occurrences = defaultdict(int)
    for i,q in enumerate(labels):
        for j in positions(q): occurrences[j] |= 1<<i
    repeated = [(edges,1<<j) for j,edges in occurrences.items() if edges.bit_count()>1]
    counters = [0]*5

    @cache
    def exterior(active):
        return sum(bit for arcs,bit in repeated if active&arcs and arcs&~active)

    def store(out,retained):
        counters[0] += 1
        counters[1] += len(out)
        counters[2] = max(counters[2],len(out))
        counters[3] = max(counters[3],retained.bit_count())
        check(counters[1]<=cap,'state limit')
        return tuple((d,q,v) for (d,q),v in out.items() if v)

    def emit(out,d,q,val,keep):
        key = d,q&keep
        release = (q&~keep).bit_count()
        if shifted:
            for _ in range(release):val -= val<<radix
        elif release:
            val <<= release*radix
        out[key] = out.get(key,0)+val

    @cache
    def resolve(i):
        width = sides[i].bit_count()
        keep = exterior(includes[i]|(1<<i))
        out = {}
        for d,q,t in forest(includes[i]):
            count = t*f(width-d)
            if shifted and labels[i]:
                subset = labels[i]
                while subset:
                    emit(out,width-1,q|subset,-count if subset.bit_count()%2 else count,keep)
                    subset = (subset-1)&labels[i]
            else:
                if labels[i]:emit(out,width-1,q|labels[i],count,keep)
                emit(out,width-1,q,-count,keep)
        return store(out,keep)

    @cache
    def forest(active):
        if not active:return ((0,0,1),)
        free = min((p&active for p in (reversed(ports) if reverse else ports) if p&active),
                   key=int.bit_count)
        keep = exterior(active)
        out = {}
        for d,q,t in forest(active^free):
            emit(out,d,q,t,keep)
        for i in positions(free):
            remainder = forest(active&~meets[i])
            for d,q,t in resolve(i):
                counters[4] += len(remainder)
                for e,r,h in remainder:
                    emit(out,d+e,q|r,t*h,keep)
        return store(out,keep)

    answer = 0
    for d,q,t in forest((1<<len(terms))-1):
        check(q==0,'unreleased credit')
        answer += t*f(n-d)
    forest.cache_clear()
    resolve.cache_clear()
    exterior.cache_clear()
    check(answer>=0,'negative tally')
    bins = []
    while answer:
        bins.append(answer&((1<<radix)-1))
        answer >>= radix
    check(sum(bins)<=f(n) and len(bins)<=len(occurrences)+1,'overflow')
    return tuple(bins),tuple(counters)


def convolve(rows):
    data = [1]
    for row in rows:
        result = [0]*(len(row)+len(data)-1)
        for i,a in enumerate(data):
            if a:
                for j,b in enumerate(row):
                    if b:result[i+j]+=a*b
        data = result
    return tuple(data)
