"""Sharp fractional pricing of nested site events at each exact mark count."""
from argparse import ArgumentParser
from functools import cache
from itertools import accumulate, product
import json
from pathlib import Path
from a21_marked import ROOT, BOXES, SITES, check, pinned, read, table
from a21_marked_audit import records


@cache
def outcomes(sizes,d):
    """Saturating an unused failure allowance can only remove memberships."""
    start = [0,*accumulate(sizes)]
    rows = []
    for failures in product(*(range(n+1) for n in sizes)):
        if sum(failures)==d:
            rows.append(tuple(j for i,q in enumerate(failures)
                              for j in range(start[i]+q,start[i+1])))
    return rows


def certify(sizes,d,budget,den,prices,assignments):
    """Check both dual and primal, with no numerical tolerances or pivot state."""
    check(den>0 and min(prices)>=0 and len(prices)==len(budget)==sum(sizes), 'bad prices')
    # A cheap suffix of each site's nested thresholds carries the quoted charge.
    # Minimize over every legal total failure count, independently of outcomes().
    dp = [0]
    offset = 0
    for n in sizes:
        cost = [sum(prices[offset+q:offset+n]) for q in range(n+1)]
        dp = [min(dp[i]+cost[t-i] for i in range(max(t-n,0),min(t+1,len(dp))))
              for t in range(min(len(dp)+n,d+1))]
        offset += n
    check(min(dp)>=den, 'uncovered survivor')
    used = [0]*len(prices)
    columns = outcomes(sizes,d)
    for k,q in assignments:
        check(0<=k<len(columns) and q>0,'bad packing')
        for j in columns[k]:
            used[j] += q
    check(all(v<=den*m for m,v in zip(budget,used,strict=True)), 'excessive packing')
    obj = sum(m*p for m,p in zip(budget,prices,strict=True))
    check(sum(q for k,q in assignments)==obj, 'pricing gap')
    return obj//den


def solve(sizes,d,budget):
    """Revised simplex with Bland order and a common integer scale.

    Columns are feasible threshold memberships, followed by unit slack
    columns. The returned primal and dual pair are verified independently.
    """
    check(0<=d<sum(sizes) and min(budget)>=0,'invalid problem')
    vectors = outcomes(sizes,d)
    n,m = len(vectors),len(budget)
    cols = vectors+[(j,) for j in range(m)]
    basis = list(range(n,n+m))
    inverse = [[int(i==j) for j in range(m)]+[budget[i]] for i in range(m)]
    scale = 1
    for _ in range(10000):
        prices = [sum(row[j] for i,row in zip(basis,inverse) if i<n) for j in range(m)]
        enter = next((i for i,v in enumerate(cols)
                      if sum(prices[j] for j in v)<(scale if i<n else 0)),None)
        if enter is None:
            packed = [(i,r[-1]) for i,r in zip(basis,inverse) if i<n and r[-1]]
            answer = certify(sizes,d,budget,scale,prices,packed)
            return answer,scale,prices,packed
        steps = [sum(row[j] for j in cols[enter]) for row in inverse]
        drop = None
        for i,v in enumerate(steps):
            if v<=0:
                continue
            if drop is None or (inverse[i][-1]*steps[drop],basis[i]) < (inverse[drop][-1]*v,basis[drop]):
                drop = i
        check(drop is not None, 'unbounded incidence problem')
        pivot = steps[drop]
        for j,q in enumerate(steps):
            if j!=drop:
                inverse[j] = [(pivot*v-q*u)//scale for v,u in zip(inverse[j],inverse[drop])]
        scale = pivot
        basis[drop] = enter
    raise AssertionError('simplex iteration limit')


def prefix(hist,d,margins):
    count,h = hist,0
    for k,budget in enumerate(accumulate(sorted(margins)),1):
        if k>d and budget//(k-d)<count:
            count,h = budget//(k-d),k
    return count,h


def values(r,key):
    return tuple(map(int,r[key].split(',')))


def stage_one(hist,data,w,d,sites):
    return prefix(hist,d,[sum(data[i][s,w] for s in range(t+1)) for i in sites for t in (2,3,4)])


def price(data,n,k,certificates,name):
    totals = [0]*4
    loose,strict = [{i:data[j,i] for i in (0,*SITES)} for j in (0,1)]
    for w in range(k,n):
        d = w-k
        count = strict[0][0,w]
        one = [sum(loose[i][s,w] for s in range(3)) for i in SITES]
        baseline = prefix(loose[0][0,w],d,one)[0]
        all_loose = stage_one(loose[0][0,w],loose,w,d,SITES)[0]
        all_strict,h = stage_one(count,strict,w,d,SITES)
        # Within each site the three events are nested. The joint mass for
        # any pair is exactly the mass of its more restrictive threshold.
        margins = [sum(strict[i][s,w] for s in range(t+1)) for i in SITES for t in (2,3,4)]
        check(count<=loose[0][0,w] and all_strict<=all_loose<=baseline,'lost a preceding policy')
        best = all_strict
        if d<len(margins):
            answer,den,prices,packed = solve((3,)*len(SITES),d,margins)
            best = min(count,answer)
            check(best<=all_strict,'prefix beats optimum')
            certificates.append((*name,k,w,h,count,all_strict,best,den,
                                 ','.join(map(str,prices)),','.join(f'{i}/{q}' for i,q in packed) or '-'))
        totals = [x+y for x,y in zip(totals,(baseline,all_loose,all_strict,best),strict=True)]
    return tuple(totals)


def panel(source,output,archive):
    base = pinned(archive)
    menus = {(int(r['box']),int(r['class'])):(int(r['source_box']),int(r['source_class']))
             for r in read(source,'menus.tsv')}
    certs,breakdown,joint,buckets = [],[],[],[]
    cumulative = [0]*5
    memo,cache = {},{}
    for r,meta,row in zip(read(base,'exact-marks.tsv'),read(base,'distinguish.tsv'),
                          read(base,'exact-bounds.tsv'),strict=True):
        b,c = int(r['box']),int(r['class'])
        check(all((int(t['box']),int(t['class']))==(b,c) for t in (meta,row)),'mismatched premises')
        old = int(row['ways'])*int(row['best'])
        totals = [old]*5
        if b in BOXES:
            name = menus.pop((b,c))
            hist = values(r,'histogram')
            n = len(hist)
            k = int(meta['base'])+int(meta['questions'])-853
            if name not in cache:
                data = cache[name] = records(source,*name,n)
                for legal in (0,1):
                    for w in range(n):
                        mass = data[legal,0][0,w]
                        for i in SITES:
                            counts = [sum(data[legal,i][t,w] for t in range(3)),
                                      data[legal,i][3,w],data[legal,i][4,w]]
                            joint.append((*name,legal,i,w,mass,*counts,mass-sum(counts)))
            data = cache[name]
            subtotal = [0]*5
            for d,(copies,limit) in enumerate(zip(values(r,'excess'),values(r,'combined_counts'),strict=True)):
                key = (*name,k+d)
                if key not in memo:
                    memo[key] = price(data,n,k+d,certs,name)
                charges = [limit]+[min(limit,v) for v in memo[key]]
                buckets.append((b,c,k+d,copies,*charges))
                subtotal = [v+copies*z for v,z in zip(subtotal,charges)]
            totals = [int(row['ways'])*min(int(row['intersection']),v) for v in subtotal]
            check(totals[0]==old,'changed A20 cap')
            breakdown.append((b,c,*totals))
        cumulative = [x+y for x,y in zip(cumulative,totals)]
    check(not menus and len(breakdown)==12 and
          cumulative[0]==int(json.loads((base/'regions.json').read_text())['upper']), 'failed aggregate')
    output.mkdir(parents=True,exist_ok=True)
    headings = 'a20 threshold2 nested banned priced'
    table(output/'d6-classes.tsv','box class '+headings,breakdown)
    table(output/'d6-buckets.tsv','box class required copies '+headings,buckets)
    table(output/'d6-joint.tsv','box class ban site marks mass le2 eq3 eq4 gt4',joint)
    table(output/'d6-dual.tsv','box class required marks prefix mass bound priced scale prices packing',certs)
    table(output/'d6-total.tsv',headings,[cumulative])
    print(cumulative,'improved prices',sum(t[6]>t[7] for t in certs),'of',len(certs),flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    panel(a.source,a.output,a.data)
