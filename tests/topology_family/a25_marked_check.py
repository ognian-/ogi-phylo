"""Small literal named checks, reversed traversal and d6 ledger arithmetic."""
from collections import Counter
from itertools import combinations
from pathlib import Path
from subprocess import check_output
from a15_marked_oracle import sides,trees
from a25_marked import Panel,check,encode,filename,parser,read
from a25_marked_prices import bits,matching,pay,resolve
from a25_marked_chain import budget
from a24_marked_union import make


def literal(t,query):
    if isinstance(t,int): return query[t.bit_length()-1],0
    (x,a),(y,b) = (literal(s,query) for s in t)
    return x&y or x|y,a+b+int(not x&y)


def score(t,query):
    x,c = literal(t,query)
    return c+int(not x&query[-1])


def tiny(engine,required,wide):
    n = 6
    root = (1<<n)-1
    parts = {root:tuple(bits(root))}
    if required:
        parts[3] = 1,2
        parts[root] = (3,*bits(root^3))
    bans = {12,24}
    def column(a,b=0):
        return tuple(3 if b>>i&1 else 1 if a>>i&1 else 2 for i in range(n+1))
    # A repeated grant and a site with two explanations. The leading
    # copies in the wide menu reach the second 64-bit limb.
    query = [column(5,2)]*(69 if wide else 2)+[column(v) for v in (9,17,33,6,10,20,40,25,26,38,21)]
    _,labels,_ = make(parts,dict(enumerate(query)),bans,False)
    edges = {s:0 for s in parts if s!=root}
    for v,lst in labels.items():
        for side,ids in lst.items():
            cut = sum(x for i,x in enumerate(parts[v]) if side>>i&1)
            edges[cut] = sum(1<<j for j in ids)
    edges = dict(sorted(edges.items()))
    forces = [tuple(sum(1<<i for i,x in enumerate(row) if x==z) for z in (1,2)) for row in zip(*query)]
    offers = [(0,0)]
    domain = []
    for tree in trees(root):
        actual = set(sides(tree)[1])
        if actual&bans or not parts.keys()<=actual:continue
        earned = 0
        for clade in actual:earned |= edges.get(clade,0)
        costs = [score(tree,col) for col in query]
        check(earned==sum(1<<i for i,x in enumerate(costs) if x==1),'bad one-change set')
        domain.append((tree,actual,earned,costs))
    k = max(2*len(query)-sum(costs) for t,x,e,costs in domain)-1
    # Demand no particular credit in the oracle sweep, so all strata
    # through the all-unearned hierarchy are examined.
    test_k = -len(query)*n
    result = check_output([engine],input=encode(n,test_k,forces,edges,offers,20000)).splitlines()
    records = {int(x)<<64|int(y):int(d) for x,y,d in (s.split() for s in result[1:])}
    expected = set()
    retained = Counter()
    for tree,actual,earned,costs in domain:
        options = [i for i,(s,g) in enumerate(edges.items()) if s in actual and g]
        covers_here = set()
        for size in range(len(options)+1):
            for subset in combinations(options,size):
                choice = sum(1<<i for i in subset)
                if any(c&choice==c for c in covers_here):continue
                union = 0
                for i in subset:union |= list(edges.values())[i]
                if union==earned:covers_here.add(choice)
        check(bool(covers_here),'no minimal witness')
        for choice in covers_here:
            expected.add(choice)
            _,mass,c,twice,over,clashes = resolve(n,forces,edges,choice)
            check(c==earned,'different credit')
            slack = pay(c,test_k,over,offers)[0][0]
            check(slack==records[choice],'C++/Python demand mismatch')
            # Compare the per-site soft score and every crossing clause
            # against the literal Fitch vector on this binary resolution.
            extra = {}
            for i,cost in enumerate(costs):
                m = 2+sum(z>>i&1 for z in over)
                extra[1<<i] = max(2,cost)-m
                check(extra[1<<i]>=0,'excess overcharge')
            for e in clashes:
                check(sum(extra[b] for b in bits(e))>=1,'invalid crossing')
            check(slack-matching(clashes,0)>=2*len(query)-sum(costs)-test_k,'matching overcharge')
            if 2*len(query)-sum(costs)>=k:retained[choice]+=1
    # A compatible partial hierarchy can force a further grant in every
    # legal binary completion. The cover deliberately keeps it anyway.
    check(expected<=set(records),'missing a physically realized witness')
    subsets = set()
    for chosen in range(1<<len(edges)):
        items = [(s,g) for j,(s,g) in enumerate(edges.items()) if chosen>>j&1]
        if any(s&t not in (0,s,t) for (s,_),(t,_) in combinations(items,2)):continue
        for s,g in items:
            private = g
            for t,h in items:
                if s!=t:private &= ~h
            if not private:break
        else: subsets.add(chosen)
    check(subsets==set(records),'incomplete compatible subset enumeration')
    actual = check_output([engine],input=encode(n,k,forces,edges,offers,20000)).splitlines()
    high = {int(x)<<64|int(y):int(d) for x,y,d in (s.split() for s in actual[1:])}
    check(high=={x:d+test_k-k for x,d in records.items() if d+test_k>=k},'cutoff changed enumeration')
    check(retained.keys()<=high.keys(),'true optimum excluded')
    for x,value in retained.items():
        check(value<=resolve(n,forces,edges,x)[1],'volume too small')
    print('toy',required,wide,len(domain),len(expected),len(high),flush=True)


def graphs():
    # Exhaust every graph on five vertices and every budget.
    pairs = [1<<i|1<<j for i,j in combinations(range(5),2)]
    for q in range(1<<len(pairs)):
        edges = tuple(e for j,e in enumerate(pairs) if q>>j&1)
        tau = min(x.bit_count() for x in range(32) if all(x&e for e in edges))
        for d in range(6):
            check(budget(edges,d)==max(-1,d-tau),'vertex cover mismatch')


def audit(out,engine,panel):
    for ref in ((34,2),(34,4),(3,2),(3,4),(97,2)):
        n,k,forces,edges,offers,*_ = panel.menu(ref)
        reverse = check_output([engine,'reverse'],input=encode(n,k,forces,edges,offers,20000)).splitlines()
        source = (out/'witness'/filename(ref)).read_bytes().splitlines()
        check(reverse[0].split()[1:]==source[0].split()[1:] and reverse[1:]==source[1:],
              'different witnesses in the reverse enumeration')
        print('reverse',*ref,flush=True)
    records = read(out,'d6-ledgers.tsv')
    key = lambda r:(int(r['box']),int(r['class']))
    check(len(records)==552 and set(map(key,records))==panel.prior.keys(),'incomplete ledger')
    base = {key(r):r for r in read(out,'d6-rows.tsv')}
    prices = {key(r):r for r in read(out,'d6-chain.tsv')}
    total, = read(out,'d6-final.tsv')
    columns = 'prior separate matching cover P joint'.split()
    for r in records:
        x = key(r)
        p = panel.refs[x]
        values = [int(r[t]) for t in columns]
        check(values==sorted(values,reverse=True) and values[-1]>=0,'invalid bound sequence')
        check(values[:3]==[panel.prior[x],int(base[x]['separate']),int(base[x]['joint'])],'base changed')
        if p in prices:
            k = min(panel.meta[u] for u in panel.aliases[p])
            for t,price in zip(('cover_volume','P_volume','joint_volume'),values[3:],strict=True):
                by_slack = list(map(int,prices[p][t].split(',')))
                v = sum(panel.ways[x]*copies*sum(by_slack[max(0,panel.meta[x]-k+j):])
                        for j,copies in enumerate(panel.copies[x]))
                check(min(values[2],v)==price,'wrong exterior multiplicity')
        else:
            check(len(set(values[2:]))==1,'unmeasured class changed')
    for c in columns:
        check(sum(int(r[c]) for r in records)==int(total[c]),'wrong aggregate')
    check(int(total['zero'])==sum(int(r['joint'])==0 for r in records) and
          int(total['improved'])==sum(int(r['joint'])<panel.prior[key(r)] for r in records),'wrong census')
    print('verified',len(records),'classes',len(prices),'coupled menus')


if __name__=='__main__':
    p = parser()
    p.add_argument('engine',type=Path)
    a = p.parse_args()
    graphs()
    for required in (False,True):
        for wide in (False,True): tiny(a.engine,required,wide)
    audit(a.out,a.engine,Panel(a.data))
