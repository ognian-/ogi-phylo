"""Price the remaining slack with a vertex cover and ordered score pair."""
from collections import Counter
from functools import lru_cache
from a17_marked_pilot import curve
from a25_marked import read
from a25_marked_prices import Panel,bits,check,covers,matching,parser,pay,resolve,table

FOCUS = [(b,c) for b in (3,34,75,112) for c in (2,4)]


@lru_cache(maxsize=16384)
def budget(edges,limit):
    """Return max(-1, limit - minimum vertex cover size)."""
    if limit<0 or matching(edges,0)>limit:return -1
    if not edges:return limit
    # In any cover at least one endpoint of this edge must be paid.
    return max(budget(tuple(z for z in edges if not z&i),limit-1) for i in bits(edges[0]))


def axes(ref,ids,q):
    b = ref[0]
    group = [1035,1482] if b==3 else [1035,1482,2166]
    last = 2166 if b==3 else 1665
    i,j = ids.index(group[0]),ids.index(last)
    x,y = q[i],q[j]
    check(3 not in x and y.count(3)==1,'changed ambiguity')
    flip = tuple(3-t for t in x)
    check(all(q[ids.index(r)] in (x,flip) for r in group) and
          any(all(t==3 or s==t for s,t in zip(v,y,strict=True)) for v in (x,flip)),
          'unordered scores')
    return i,j,sum(1<<ids.index(r) for r in group),1<<j


def chain(parts,x,y,mass):
    # y is a one-terminal relaxation of x. The two CDFs interleave.
    first,second = curve(parts,x),curve(parts,y)
    prior = 0
    joint = {}
    for d,(a,b) in enumerate(zip(first,second,strict=True)):
        check(prior<=a<=b<=mass,'invalid score interleave')
        if a>prior:joint[d,d] = a-prior
        if b>a:joint[d+1,d] = b-a
        prior = b
    check(sum(joint.values())==mass,'changed resolution volume')
    return joint


def reprice(panel,out,ref,physical,receipts,gaps):
    n,k,forces,edges,offers,q,ids,bans = panel.menu(ref)
    i,j,P,Q = axes(ref,ids,q)
    hist = [Counter() for _ in range(3)]
    passed = Counter()
    for x,d in covers(out,ref)[1]:
        parts,mass,c,two,over,clashes = resolve(n,forces,edges,x)
        if x in physical:
            r = physical[x]
            a,b = (ids.index(int(r[t])) for t in ('i','j'))
            check((1<<a|1<<b) in clashes,'missing joint incompatibility')
            one,other = curve(parts,q[a]),curve(parts,q[b])
            u,v = int(r['minimum_i']),int(r['minimum_j'])
            check(one[u-1]==other[v-1]==0 and one[u] and other[v],'missing separate support')
            check(one[u]+other[v]<=mass,'impossible separate minima')
            ordered = chain(parts,q[i],q[j],mass)
            gaps.append((*ref,hex(x),ids[a],ids[b],u,v,mass,one[u],other[v],
                         min(one[u],other[v]),0,ids[i],ids[j],len(ordered)))
        quotes = pay(c,k,over,offers)
        check(min(a for a,u in quotes)==d,'wrong scalar slack')
        passed['soft'] += 1
        passed['cross'] += bool(clashes)
        if min(a-matching(clashes,u) for a,u in quotes)<0:continue
        passed['matching'] += 1
        v = min(budget(tuple(e for e in clashes if not e&u),a) for a,u in quotes)
        if v<0:continue
        passed['cover'] += 1
        hist[0][v] += mass
        # Reserve P,Q before paying the residual conflicts. Their soft
        # scores are already priced. Charge only the incremental excess.
        base_p = 2+sum(bool(z>>i&1) for z in over)
        base_q = 2+sum(bool(z>>j&1) for z in over)
        rates = set()
        for a,u in quotes:
            free = budget(tuple(e for e in clashes if not e&(u|P|Q)),a)
            check(free>=v,'invalid support reservation')
            rates.add((free,(P&~u).bit_count(),(Q&~u).bit_count()))
        controlled = Counter()
        for (p,s),ways in chain(parts,q[i],q[j],mass).items():
            dx,dy = max(0,p-base_p),max(0,s-base_q)
            one = min([v]+[a-r*dx for a,r,t in rates])
            both = min([v]+[a-r*dx-t*dy for a,r,t in rates])
            if one>=0:hist[1][one] += ways
            if both>=0:
                hist[2][both] += ways
                controlled[both] += ways
        passed['chain'] += bool(controlled)
    receipts.append((*ref,*(passed[g] for g in ('soft','cross','matching','cover','chain')),
                     *(','.join(str(z[i]) for i in range(max(z,default=0)+1)) for z in hist)))
    for r in panel.aliases[ref]:
        yield r,[panel.ways[r]*sum(copies*mass for j,copies in enumerate(panel.copies[r])
                                  for d,mass in z.items() if d>=panel.meta[r]+j-k) for z in hist]


def run(panel,out):
    records,faces,advanced = [],[],{}
    for ref in FOCUS:
        physical = {int(r['cuts'],16):r for r in read(out,'d6-physical.tsv')
                    if (int(r['box']),int(r['class']))==ref}
        advanced.update(reprice(panel,out,ref,physical,records,faces))
        print(records[-1][:7],flush=True)
    check(len(faces)==4,'unmeasured profiles')
    table(out/'d6-transport.tsv','box class cuts i j min_i min_j volume low_i low_j maximum actual P Q bins',faces)
    table(out/'d6-chain.tsv','box class soft cross matched covered chained cover_volume P_volume joint_volume',records)
    ledger = []
    for row in read(out,'d6-rows.tsv'):
        r = int(row['box']),int(row['class'])
        old = [int(row[t]) for t in ('prior','separate','joint')]
        values = advanced.get(r,[old[-1]]*3)
        check(values[0]>=values[1]>=values[2]>=0,'loosened score prices')
        ledger.append((*r,*old,*(min(old[-1],v) for v in values)))
    fields = 'prior separate matching cover P joint'
    table(out/'d6-ledgers.tsv','box class '+fields,ledger)
    totals = [sum(row[j] for row in ledger) for j in range(2,8)]
    table(out/'d6-final.tsv','classes improved zero '+fields,
          [(len(ledger),sum(r[-1]<r[2] for r in ledger),sum(not r[-1] for r in ledger),*totals)])
    print(totals)


if __name__=='__main__':
    a = parser().parse_args()
    run(Panel(a.data),a.out)
