"""Separate tight allocations by the number of components after deleting edge colours."""
from argparse import ArgumentParser
from collections import Counter
from itertools import combinations
from pathlib import Path
from math import gcd
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a28_reprice import Results
from a30_read import aligned
from a31_frontier import model
from a31_grid import pairs, triples
from a33_grow import Growth, pack, BIAS, WIDTH
from a34_data import A33, incoming
from a34_frontier import RANKS

LIMIT = 24000
STATS = ('rank wave seeds tight4 tight5 tight6 subsets conflicts growth disconnected '
         'conditional rows')
CUT = 'rank wave sites removed cells parts distinct gap kind body rhs paid'
STAMP = 'rank wave cpu_ns'
PROPER = 'rank wave sites subset cells cost tight tests conflicts'
BILL = 'rank wave seeds growth_trials unions rows joins proposed subsets found grow_ns join_ns colour_ns'


def components(words,fixed):
    """Literal induced graph with all changes in 'fixed' forbidden."""
    todo = set(words)
    count = 0
    while todo:
        seen = [todo.pop()]
        count += 1
        while seen:
            x = seen.pop()
            more = {y for y in todo if all(x[j]==y[j] for j in fixed)
                    and sum(a!=b for a,b in zip(x,y,strict=True))==1}
            todo -= more
            seen.extend(more)
    return count


def certificate(sites,removed,cells,parts,distinct,floor):
    # Under equality on S, the tree after contracting all unchanged edges
    # spans the observed words by unit Hamming edges. If removing colours
    # C leaves r components, at least r-1 changes have colours in C.
    diff = parts-distinct
    check(diff>=0,'impossible rank')
    body = Counter(removed)
    body.update({i:diff for i in sites})
    rhs = parts-1+diff*(cells-1)-sum(floor[i]*c for i,c in body.items())
    unit = gcd(rhs,*body.values())
    check(unit and rhs>0,'empty colour cut')
    return tuple(sorted((i,c//unit) for i,c in body.items() if c)),rhs//unit


def ranks(words,cost):
    """Enumerate all nonempty sets of allowed edge colours with incremental union."""
    m,n = len(cost),len(words)
    edges = []
    for j in range(m):
        rep = {}
        links = []
        for i,v in enumerate(words):
            u = v[:j]+v[j+1:]
            if u in rep:
                links.append((rep[u],i))
            else:
                rep[u] = i
        edges.append(links)
    def visit(k,labels,parts,removed,left):
        for j in range(k,m):
            new = labels.copy()
            count = parts
            for u,v in edges[j]:
                a,b = new[u],new[v]
                if a!=b:
                    new = [a if x==b else x for x in new]
                    count -= 1
            rest = removed^(1<<j)
            price = left-cost[j]
            if price<count-1:
                yield rest,count
            yield from visit(j+1,new,count,rest,price)
    yield from visit(0,list(range(n)),n,(1<<m)-1,sum(cost))


def search(bank,grow,order,n,wave,x):
    sites = grow.sites
    costs = {i:bank.proof.floor[i]+x.get(i,0) for i in sites}
    check(0<=min(costs.values())<=max(costs.values())<BIAS,'wrong paid changes')
    limit = grow.high+pack(costs.values())
    seeds = [g for g,v in grow.list if all(i in x for i in g) and sum(x[i] for i in g)==v]
    buckets = {3:dict.fromkeys(seeds),4:{},5:{},6:{}}
    def observed(g):
        current = [(grow.entire,())]
        for i in g:
            current = [(q,word+(k,)) for u,word in current
                       for k,v in enumerate(bank.patterns[i]) if (q:=u&v)]
        return current
    stats = Counter(seeds=len(seeds))
    candidates = {}
    for size in (3,4,5,6):
        for g in buckets[size]:
            cells = observed(g)
            cost = [costs[i] for i in g]
            check(len(cells)==sum(cost)+1,'non-tight colour trial')
            stats['subsets'] += (1<<size)-1
            failed = list(ranks([word for bits,word in cells],cost))
            if failed:
                stats['conflicts'] += 1
                # A charged projection on a proper subset already suffices
                # on some trials. Separate these from new obstructions.
                for bits,count in failed:
                    indexes = [j for j in range(size) if bits>>j&1]
                    selected = tuple(g[j] for j in indexes)
                    distinct = len({tuple(word[j] for j in indexes) for mask,word in cells})
                    kind = 'growth' if sum(costs[i] for i in selected)<distinct-1 else (
                        'conditional' if selected else 'disconnected')
                    stats[kind] += 1
                    if kind=='growth':
                        continue
                    cut = certificate(g,selected,len(cells),count,distinct,bank.proof.floor)
                    if cut not in candidates:
                        candidates[cut] = g,selected,len(cells),count,distinct,kind
            if size==6 or size>3 and len(buckets[size+1])>=LIMIT:
                continue
            flags = limit-sum(grow.fees(bits) for bits,word in cells)
            quota = [len(order),len(order)] if size==3 else [2,2]
            for i in order:
                positive = int(i in x)
                if i in g or not quota[positive]:
                    continue
                if (flags>>(WIDTH*grow.index[i]))&4095!=BIAS:
                    continue
                q = tuple(sorted((*g,i)))
                buckets[size+1][q] = None
                quota[positive] -= 1
                if not any(quota) or len(buckets[size+1])>=LIMIT:
                    break
    output = []
    for (body,rhs),(g,c,m,r,d,kind) in sorted(candidates.items(),key=lambda z:(len(z[1][0]),z[0]))[:24]:
        words = set(bank.proof.values(g))
        indexes = [g.index(i) for i in c]
        v = len({tuple(w[k] for k in indexes) for w in words})
        paid = sum(x.get(i,0)*a for i,a in body)
        check((len(words),components(words,indexes),v)==(m,r,d) and
              sum(costs[i] for i in c)>=d-1 and rhs>paid,'false component obstruction')
        output.append((n,wave,','.join(map(str,g)),','.join(map(str,c)) or '-',m,r,d,r-d,
                       kind,terms(dict(body)),rhs,paid))
    return (n,wave,len(seeds),*(len(buckets[k]) for k in (4,5,6)),*(stats[k] for k in
            ('subsets','conflicts','growth','disconnected','conditional')),len(output)),output


def licensed(root):
    return list(dict.fromkeys((tuple(parse_terms(r['body']).items()),int(r['rhs']))
                for r in records(root/'d10-colour-rows.tsv',CUT.split())))


def run(root,data,mode):
    incoming(data)
    s = model(data)
    grow = Growth(s.b,tuple(triples(s.b,pairs(s.b))))
    pressure = [int(r['site']) for r in records(data/A33/'d10-all-pressures.tsv')]
    order = list(dict.fromkeys([*pressure,*s.b.copies]))
    check(set(order)==set(s.b.copies),'foreign pressure site')
    measurements = Results(root/'d10-colours.tsv',STATS,mode=='check')
    cuts = Results(root/'d10-colour-rows.tsv',CUT,mode=='check')
    if mode=='fit':
        times = Results(root/'colour-times.tsv',STAMP,False)
    else:
        times = iter(records(root/'colour-times.tsv',STAMP.split()))
    for stage in RANKS:
        for q in records(root/stage/'offers.tsv'):
            n,w = int(q['rank']),int(q['wave'])
            begin = process_time_ns()
            stats,rows = search(s.b,grow,order,n,w,parse_terms(q['physical']))
            measurements.add(stats)
            for row in rows:
                cuts.add(row)
            spent = process_time_ns()-begin
            print('colours',*stats,round(spent/1e9,3),flush=True)
            if mode=='fit':
                times.add((n,w,spent))
            else:
                r = next(times)
                check((r['rank'],r['wave'])==(str(n),str(w)) and int(r['cpu_ns'])>0,
                      'unpaid component query')
    measurements.finish()
    cuts.finish()
    if mode=='fit':
        times.finish()
    else:
        check(next(times,None) is None,'unread component cost')


def subsets(root,data,reading):
    """Retry the component test on every proper subprojection of each new row."""
    bank = model(data).b
    result = Results(root/'d10-subsets.tsv',PROPER,reading)
    offers = {(r['rank'],r['wave']):parse_terms(r['physical']) for name in RANKS
              for r in records(root/name/'offers.tsv')}
    for r in records(root/'d10-colour-rows.tsv',CUT.split()):
        n,w = r['rank'],r['wave']
        x = offers[n,w]
        g = tuple(map(int,r['sites'].split(',')))
        for size in range(1,len(g)+1):
            for subset in combinations(g,size):
                words = sorted(set(bank.proof.values(subset)))
                cost = [x.get(i,0)+bank.proof.floor[i] for i in subset]
                tight = sum(cost)==len(words)-1
                check(sum(cost)>=len(words)-1,'prior subset count was sufficient')
                trials = bad = 0
                if tight:
                    for mask in range((1<<size)-1):
                        fixed = [j for j in range(size) if mask>>j&1]
                        trials += 1
                        bad += int(sum(cost[j] for j in fixed)<components(words,fixed)-1)
                result.add((n,w,r['sites'],','.join(map(str,subset)),len(words),sum(cost),
                            int(tight),trials,bad))
    result.finish()


def audit(root,states):
    """Match the colour receipts to each original trial and exact subset list."""
    subset = iter(records(root/'d10-subsets.tsv',PROPER.split()))
    cuts = iter(records(root/'d10-colour-rows.tsv',CUT.split()))
    costs = iter(records(root/'colour-times.tsv',STAMP.split()))
    measured = iter(records(root/'d10-colours.tsv',STATS.split()))
    for stage in RANKS:
        stamps = {(int(r['rank']),int(r['wave']),r['phase']):int(r['cpu_ns'])
                  for r in records(root/stage/'times.tsv')}
        work = records(root/stage/'work.tsv')
        probes = records(root/stage/'probes.tsv')
        for w,p in zip(work,probes,strict=True):
            c,t = next(measured),next(costs)
            n,wave,seeds = (int(w[k]) for k in ('rank','wave','seeds'))
            aligned(c,'rank wave seeds',(n,wave,seeds))
            aligned(p,'rank wave eligible',(n,wave,seeds))
            aligned(t,'rank wave',(n,wave))
            steps = 7*seeds+sum((2**k-1)*int(c['tight'+str(k)]) for k in (4,5,6))
            check(int(c['subsets'])==steps and 0<=int(c['rows'])<=24 and int(t['cpu_ns'])>0,
                  'wrong colour bill')
            for _ in range(int(c['rows'])):
                item = next(cuts)
                aligned(item,'rank wave',(n,wave))
                sites = tuple(map(int,item['sites'].split(',')))
                check(3<=len(sites)<=6 and int(item['parts'])-int(item['distinct'])==int(item['gap'])
                      and int(item['paid'])<int(item['rhs']),'unlicensed component cut')
                for size in range(1,len(sites)+1):
                    for sub in combinations(sites,size):
                        r = next(subset)
                        aligned(r,'rank wave sites subset',(n,wave,item['sites'],','.join(map(str,sub))))
                        cells,cost,tight,tests,bad = (int(r[k]) for k in PROPER.split()[4:])
                        check(cost>=cells-1 and tight==int(cost==cells-1) and tests==tight*(2**size-1)
                              and 0<=bad<=tests,'unpaid subprojection')
                check(bad and cells==int(item['cells']),'lost component conflict')
            check(states[n].stats['offers']>0,'unpaid offer')
            yield (n,wave,seeds,w['trials'],w['joined'],w['retained'],p['tested'],p['trials'],
                   steps,c['rows'],stamps[n,wave,'grow'],stamps[n,wave,'join'],t['cpu_ns'])
    check(all(next(it,None) is None for it in (subset,cuts,costs,measured)),'unused colour work')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','check','measure'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
