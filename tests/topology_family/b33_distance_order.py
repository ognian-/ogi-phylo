"""Recompute all conditional process charges and optimize 13! proof orders."""
from collections import Counter
from itertools import permutations
from math import factorial

from b20_distance_report import check, records
from b28_distance_report import numbers
from b29_distance_report import table


def imports(path, cuts):
    # Work backwards only through the donor descendants. Keep byte
    # positions rather than holding all 32 million productions in RAM.
    owner = Counter()
    for j,c in enumerate(cuts):
        owner[c['image']] |= 1<<j
    charges = Counter()
    with path.open('rb') as stream:
        next(stream)
        pos = stream.tell()
        positions = []
        for line in stream:
            positions.append(pos)
            pos += len(line)
        for i in reversed(range(len(positions))):
            if not owner[i]:
                continue
            stream.seek(positions[i])
            index,_,_,pairs = stream.readline().split()
            check(int(index)==i,'unsorted donor node')
            if pairs==b'-':
                continue
            for pair in pairs.split(b','):
                x,y = map(int,pair.split(b'/'))
                owner[x] |= owner[i]
                owner[y] |= owner[i]
                charges[owner[i]] += 1
    return charges


def source_graph(path,cuts):
    marks = {c['state']:1<<i for i,c in enumerate(cuts)}
    chart,visit = [],[]
    with path.open() as stream:
        next(stream)
        for line in stream:
            index,_,_,pairs = line.split()
            i = len(visit)
            check(int(index)==i, 'unsorted source')
            arcs = [] if pairs=='-' else [tuple(map(int,p.split('/'))) for p in pairs.split(',')]
            reached = 0
            for x,y in arcs:
                reached |= visit[x]|visit[y]
            check(not (i in marks and reached), 'nested old intervention')
            chart.append(arcs)
            visit.append(reached|marks.get(i,0))
    check(visit[-1]+1==1<<len(cuts),'unreachable candidate')
    return marks,chart,visit


def retired(graph,cut):
    marks,chart,visit = graph
    # Conditional on taking the cut, paths to a product may bypass
    # every other replacement. A bypass keeps that product live even
    # when all other choices are installed.
    root = 1<<len(marks)
    incoming = [0]*len(chart)
    incoming[-1] = root
    label = marks[cut]
    charges = Counter()
    total = 0
    for i in reversed(range(len(chart))):
        if not incoming[i] or i==cut:
            continue
        owners = marks.get(i,incoming[i])
        required = label & visit[i]
        for x,y in chart[i]:
            if required and not required & (visit[x]|visit[y]):
                continue
            incoming[x] |= owners
            incoming[y] |= owners
            total += 1
            if not owners & root:
                charges[owners] += 1
    seen = sum(mark for i,mark in marks.items() if i!=cut and incoming[i])
    return total,seen,charges


def optimize(cuts,edges):
    n = len(cuts)
    goal = (1<<n)-1
    suffix = [None]*(goal+1)
    suffix[goal] = 0,0,0,0,1
    for mask in reversed(range(goal)):
        moves = []
        for j in range(n):
            if mask>>j & 1:
                continue
            s,t,w,h,c = suffix[mask | 1<<j]
            v = edges[mask,j]
            moves.append((s+v,max(t,v),w+v,max(h,v),c))
        low,peak = min(r[:2] for r in moves)
        suffix[mask] = (low,peak,max(r[2] for r in moves),min(r[3] for r in moves),sum(r[4] for r in moves))
    low,peak,high,least,count = suffix[0]
    check(count==factorial(n), 'incomplete order search')

    # A large early cost can hide different suffix peaks. Count all
    # minimum-total paths again with the optimal global peak fixed.
    def optimum(worst=False,bound=None):
        ways = Counter({goal:1})
        orders = {goal:()}
        key = 2 if worst else 0
        for mask in reversed(range(goal)):
            candidates = []
            for j in range(n):
                b = mask|1<<j
                if b==mask or not ways[b]:
                    continue
                v = edges[mask,j]
                if (bound is None or v<=bound) and v+suffix[b][key]==suffix[mask][key]:
                    ways[mask] += ways[b]
                    candidates.append((j,)+orders[b])
            if candidates:
                orders[mask] = min(candidates)
        return ways[0],orders[0]

    minimum,_ = optimum()
    tied,best = optimum(bound=peak)
    maximum,worst = optimum(True)
    fixed = tuple(range(n))
    controls = [('minimum',best),('tested',fixed),('reverse',fixed[::-1]),('maximum',worst),
                ('increasing_exterior',tuple(sorted(fixed,key=lambda j:edges[0,j]))),
                ('alias_first',fixed[6:10]+fixed[:6]+fixed[10:])]
    rows = []
    for name,order in controls:
        mask = 0
        trace = []
        for j in order:
            trace.append(edges[mask,j])
            mask |= 1<<j
        check(mask==goal and len(trace)==n, 'incomplete schedule')
        if name=='tested':
            check(trace==[c['exterior'] for c in cuts], 'wrong physical charge')
        rows.append(dict(order=name,states=','.join(str(cuts[j]['state']) for j in order),
                         costs=','.join(map(str,trace)),total=sum(trace),peak=max(trace),
                         excess=sum(trace)-low))
    check(rows[0]['total']==low and rows[0]['peak']==peak and rows[3]['total']==high
          and 0<tied<=minimum<=count and 0<maximum<=count,'wrong extremal order')
    return dict(order=rows,schedule=[dict(permutations=count,edges=len(edges),min_total=low,
                min_peak=least,peak_at_min=peak,min_total_orders=minimum,tied=tied,max_total=high,max_orders=maximum)])


def orders(out,source,full,cuts,visits):
    graph = source_graph(source,cuts)
    donor = imports(full,cuts)
    edge = {}
    groups = []
    rows = list(map(numbers,records(out/'batch/edges.tsv')))
    n = len(cuts)
    for j,c in enumerate(cuts):
        first,seen,old = retired(graph,c['state'])
        expected = 0
        for mask in visits:
            if mask>>j & 1:
                expected |= mask ^ (1<<j)
        check(seen==expected and c['previous']==seen&((1<<j)-1)
              and sum(v for k,v in donor.items() if k>>j & 1)==c['donor_rules']
              and sum(v for k,v in donor.items() if k&((1<<(j+1))-1))==c['all_imports']
              and sum(v for k,v in donor.items() if k&((1<<j)-1))==c['prior_imports'],
              'conditional joint visibility or donor charge')
        groups.append(dict(state=c['state'],joint=seen,first=first,retirable=sum(old.values()),
                           shared_retirement=sum(v for k,v in old.items() if k.bit_count()>1),
                           shared_imports=c['prior_imports']+c['donor_rules']-c['all_imports']))
        for r in rows[j<<(n-1):(j+1)<<(n-1)]:
            k = r['set']
            gone = sum(v for owners,v in old.items() if not owners & ~k)
            fresh = sum(v for owners,v in donor.items() if k & seen & owners)
            check((k,j) not in edge and 0<=k<1<<n and not k>>j & 1
                  and all(c[h]==r[h] for h in ('state','image','tips','donor_rules'))
                  and r['index']==j and r['joint']==seen and r['retired']==gone and r['base']==first-gone
                  and r['donors']==fresh and r['exterior']==first-gone+fresh, 'conditional charge mismatch')
            edge[k,j] = r['exterior']
    check(len(rows)==len(edge)==n*(1<<(n-1)),'incomplete order graph')
    return optimize(cuts,edge) | dict(charges=groups)


def forecast(out,full,probes):
    """Replay the older literal traversal with conditional charges on V."""
    ids = (29645,33903,1739,9469,34608)
    menu = table(out/'V-candidates.tsv')
    cuts = [menu[i] for i in ids]
    graph = source_graph(out/'batch/21933-all.tsv',cuts)
    donor = imports(full,cuts)
    totals = [retired(graph,i) for i in ids]
    edges = {}
    for row in records(out/'next/plan.tsv'):
        r = numbers(row)
        k,j = r['set'],r['index']
        first,seen,old = totals[j]
        base = first-sum(v for owners,v in old.items() if not owners & ~k)
        fresh = sum(v for owners,v in donor.items() if k & seen & owners)
        check((k,j) not in edges and 0<=k<32 and 0<=j<5 and not k>>j & 1
              and all(cuts[j][h]==r[h] for h in ('state','image','tips'))
              and r['base']==base and r['donors']==fresh and r['exterior']==base+fresh
              and r['donor_rules']==sum(v for owners,v in donor.items() if owners>>j & 1),
              'wrong projected charge')
        edges[k,j] = r['exterior']
    check(len(edges)==80 and [edges[0,j] for j in (0,1)]==[p['exterior'] for p in probes],
          'incomplete five-state assessment')
    result = []
    for order in permutations(range(5)):
        mask,trace = 0,[]
        for j in order:
            trace.append(edges[mask,j])
            mask |= 1<<j
        result.append(dict(states=','.join(str(ids[j]) for j in order),
                           costs=','.join(map(str,trace)),total=sum(trace),peak=max(trace)))
    return sorted(result,key=lambda r:(r['total'],r['peak'],r['states']))
