"""Audit A20 cubic/quartic restrictions, integer allocations and composition.

A standalone C++ enumerator emits a histogram of small colored hierarchies.
This script recovers low-site volumes on those hierarchies in Python.
"""
import json
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache, cache
from hashlib import file_digest
from math import comb, prod
from itertools import combinations, product
from pathlib import Path
from subprocess import Popen, PIPE
from a17_marked import ROOT, check, ratio, read, table
from a15_marked import Fitch, contract, inputs, profiles, floor, explanations, f
from a18_marked import restrictions, colors
from a19_marked import dual, numbers

ORIGINAL = (3, 4, 6, 7)
TARGET = (*ORIGINAL, 10, 12, 13, 14, 125, 126)


@cache
def states(a,b):
    # All uncolored leaves lift freely at a common factor. For the
    # colored ones split in both orientations, then divide by two.
    if min(a,b)==0:
        return ((1 if a else 2 if b else 3, 0, f(a+b)),)
    out = Counter()
    for i in range(a+1):
        for j in range(b+1):
            if not (0 < i+j < a+b):
                continue
            factor = comb(a,i)*comb(b,j)
            for x,u,left in states(i,j):
                for y,v,right in states(a-i,b-j):
                    cost = u+v+int(not x&y)
                    if cost<=2:
                        out[x&y or x|y,cost] += factor*left*right
    check(all(count%2==0 for count in out.values()), 'nonintegral orientation')
    return tuple((mask,d,count//2) for (mask,d),count in sorted(out.items()))


@lru_cache(maxsize=90000)
def contract_counts(a,b,n,children):
    out = Counter()
    for picks in product(*children):
        paid = sum(d for _,d,_ in picks)
        if paid > 2:
            continue
        red = a+sum(x==1 for x,_,_ in picks)
        blue = b+sum(x==2 for x,_,_ in picks)
        lifts = f(n+len(picks))//f(red+blue)
        factor = lifts*prod(count for _,_,count in picks)
        for mask,cost,count in states(red,blue):
            if paid+cost<=2:
                out[mask,paid+cost] += count*factor
    return tuple((m,c,z) for (m,c),z in sorted(out.items()))


@lru_cache(maxsize=240000)
def price(key, exterior):
    # Decode child-first. Every parent follows all its children here.
    nodes = []
    while key != 1:
        check(key > 1, 'short hierarchy key')
        nodes.append((key & 7, (key>>3)&63, (key>>9)&63, (key>>15)&63))
        key >>= 21
    children = [[] for _ in nodes]
    plan = []
    for j,(p,b,a,n) in enumerate(nodes):
        plan.append(contract_counts(a,b,n,tuple(plan[k] for k in children[j])))
        if j+1 < len(nodes):
            parent = len(nodes)-1-p
            check(parent>j, 'cycle in hierarchy')
            children[parent].append(j)
    return sum(count for mask,d,count in plan[-1] if d+int(not mask&exterior)<=2)


def projected(data, prior):
    n, cols, boxes, _, cut = inputs(data/'larch3-r21.e5SIe8JE', data/'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    regions = profiles(prior, fitch)
    prices = {int(r['class']): tuple(int(z,16) or c[0] for z,c in zip(r['joint_masks'],cols,strict=True))
              for r in read(prior,'pool.tsv') if int(r['class'])}

    @cache
    def skeleton(b):
        ports, parts, bans = contract(boxes[b], n, cut, regions[b], fitch)
        states = [tuple(int(z,16) for z in format(v[1],f'0{len(cols)}x')) for v in ports]
        return states,parts,bans

    for meta in read(prior,'distinguish.tsv'):
        b,c = int(meta['box']),int(meta['class'])
        if b not in TARGET:
            continue
        ports,parts,bans = skeleton(b)
        columns = {}
        for site,masks in enumerate(zip(*ports,prices[c],strict=True),1):
            if floor(frozenset(masks)) == 1 and explanations(masks,parts,bans)[0] is not None:
                columns[site] = masks
        check(len(columns)==int(meta['questions']), 'omitted low site')
        yield b,c,parts,columns,bans


def restriction(parts, columns, bans, requests):
    stem = max(parts)+1
    edges = [(*s, k) for s,k,_ in restrictions(columns, parts, bans) if k]
    # The helper takes complete original clades and token counts.
    pairs = sorted((x, w) for x,w in edges)
    check(len(set(x for x,w in pairs)) == len(pairs), 'duplicate split')
    levels = []
    for site in requests:
        choices = colors(columns[site])
        red, blue = max(choices, key=lambda x:((x[0]|x[1]).bit_count(),x))
        check(len(choices)==1, ('ambiguous projection',site,choices))
        levels.append((red,blue))
    return (stem, tuple(sorted(parts)), tuple(pairs), tuple(levels))


def read_ledger(pipe, stem, parts, edges, queries):
    answer = []
    for red,blue in queries:
        exterior = 1 if red&stem else 2 if blue&stem else 3
        numbers = (len(parts), len(edges), red, blue, *parts, *(x for pair in edges for x in pair))
        pipe.stdin.write((' '.join(map(str,numbers))+'\n').encode())
        pipe.stdin.flush()
        count = int(pipe.stdout.readline())
        check(count>0, 'missing colored hierarchies')
        three = four = 0
        for _ in range(count):
            hi,lo,a,b = map(int,pipe.stdout.readline().split())
            v = price((hi<<64)|lo,exterior)
            three += v*a
            four += v*b
        answer.append((three, four))
    return answer


def physical(data, old, manifest, helper, original_only):
    # Original observations, price profiles and signed clades determine
    # every projected split. Preserve all label multiplicities.
    seen = {}
    plans = {}
    with Popen([str(helper)], stdin=PIPE, stdout=PIPE) as pipe:
        # Two cherries with four and two tokens, on four leaves. Each
        # cherry occurs alone twice and both occur together once.
        toy = read_ledger(pipe, 16, (15,), ((3,4),(12,2)), ((19,12),))
        check(toy == [(28,17)], 'wrong tiny support multiplicities')
        for b,c,parts,columns,bans in projected(data, old):
            events = manifest.pop((b,c))
            key = restriction(parts, columns, bans, [v[0] for v in events])
            expected = [(v[3],v[11]) for v in events]
            check(plans.setdefault(key, expected) == expected, 'different volumes on identical restrictions')
            if original_only and b not in ORIGINAL:
                continue
            if key not in seen:
                seen[key] = read_ledger(pipe,*key)
            check(seen[key] == expected, ('wrong restricted moment',b,c))
            print('reconstructed', b,c, len(seen), price.cache_info(), flush=True)
        pipe.stdin.close()
        check(pipe.wait()==0 and not manifest, 'unfinished reconstruction')
    print('distinct menus reconstructed', len(seen), 'of', len(plans), flush=True)


def envelope(hist, floor, events, incumbent):
    """Minimum over all common nonnegative cubic/quartic weights.

    On intervals with fixed ordering of histogram prices, use each
    positive price as a dual breakpoint. For each fixed subset, the price
    dual is a ratio of affine functions. Its infimum is at an endpoint.
    At a vanishing denominator with positive numerator it cannot win. A
    zero numerator at a vanishing price needs separate care, so require
    strictly positive cubic and fourth event budgets at all checked sites.
    """
    check(all(t[8]>0 and t[16]>0 for t in events), 'zero endpoint budget')
    best = (incumbent,0,0,0)
    for h in range(1,len(events)+1):
        slopes = []
        for w in range(floor, len(hist)):
            if not hist[w]:
                continue
            need = max(0, floor+h-w)
            slopes.append((need*comb(w,3),need*comb(w,4),hist[w]))
        arms = {(1,0),(0,1)}
        for (u,v,_),(r,s,_) in combinations(slopes,2):
            if (u-r)*(s-v)>0:
                arms.add((abs(s-v),abs(u-r)))
        for a,b in arms:
            budget = sum(sorted(a*t[8]+b*t[16] for t in events)[:h])
            offers = sorted((a*u+b*v, mass) for u,v,mass in slopes)
            count = expense = 0
            for price,mass in offers:
                if price:
                    best = min(best,(count+(budget-expense)//price,h,a,b))
                count += mass
                expense += mass*price
    return best


def classification(meta, row, detail, manifest):
    events = [tuple(map(int,t.split('/'))) for t in detail['fourth_events'].split(',')]
    mixed = [tuple(map(int,t.split('/'))) for t in detail['mixed_events'].split(',')]
    choices = sorted((x for x in mixed if len(x)==5 and x[1]==2), key=lambda x:x[4])[:9]
    check([x[0] for x in events]==[x[0] for x in choices], 'changed event menu')
    b,c = int(detail['box']),int(detail['class'])
    manifest[b,c] = events
    if b in ORIGINAL:
        prior = [tuple(map(int,t.split('/'))) for t in detail['winning_events'].split(',')]
        check([v[3] for v in prior] == [v[3] for v in events], 'changed cubic moment')
    for t in events:
        check(len(t)==17 and min(t)>-1, 'incomplete event')
        for s in (1,9):
            count,complete,total,used,raw,overlap,placed,net = t[s:s+8]
            check(complete<=count<=int(detail['selections']) and used<=total, 'wrong selection')
            check(complete or not any((used,raw,overlap,placed)), 'unexpected gate')
            check((b in ORIGINAL and int(detail['gates']) and t[0] in (1665,1035,1482)) or not complete,
                  'unproved conditioning')
            check(raw >= overlap+placed and net == min(total, total-used+raw-overlap-placed), 'wrong gate correction')
    hist = numbers(detail, 'histogram')
    excess = numbers(detail, 'excess')
    previous = numbers(detail, 'winning_counts' if b in ORIGINAL else 'allocation_counts')
    check(sum(n*x for n,x in zip(previous,excess,strict=True)) == int(detail['a19_upper']), 'changed prior')
    k = int(meta['base'])+int(meta['questions'])-853
    series = []
    optimal = 0
    for d, limit in enumerate(previous):
        trials = []
        for strategy,(a,p,q) in enumerate(((3,1,0),(8,1,0),(11,0,1),(16,0,1),
                                          (8,1,1),(8,1,16),(8,1,256),(8,1,4096)),1):
            values = [t[a] if strategy<=4 else t[8]+q*t[16] for t in events]
            costs = [p*comb(w,3)+q*comb(w,4) for w in range(len(hist))]
            trials.append(dual(hist,k+d,costs,values,limit,strategy))
        series.append((*[x[0] for x in trials[:4]],*min(trials)))
        exact = envelope(hist,k+d,events,limit)
        check(exact[0]<=min(trials)[0], 'failed mixture upper control')
        optimal += excess[d]*exact[0]
    keys = ('cubic_counts','gated_cubic_counts','fourth_counts','gated_fourth_counts',
            'combined_counts','combined_policy','combined_prefix')
    for name,values in zip(keys,zip(*series,strict=True),strict=True):
        check(numbers(detail,name) == list(values), ('allocation error',b,c,name))
    totals = [sum(w*y for w,y in zip(excess,weights,strict=True)) for weights in list(zip(*series,strict=True))[:5]]
    check(totals[-1]==int(row['exact']), 'wrong bucket sum')
    return totals, optimal, sum(t[2] for t in events), sum(t[10] for t in events), Counter(t[5] for t in series)


def audit(data, native, mode, output, helper, original_only=False):
    prior = data/'larch3-A19-B19.eMcgLgLA/d6'/mode
    pins = dict(t.split()[::-1] for t in (ROOT/'publication/A19-B19/d6-marked.sha256').read_text().splitlines())
    basepins = dict(t.split()[::-1] for t in (ROOT/'publication/benchmark-a18-b18.sha256').read_text().splitlines())
    for name in ('exact-marks.tsv', 'exact-bounds.tsv', 'regions.json', 'pool.tsv', 'regional.tsv',
                 'regional-inputs.tsv','regional-rules.tsv','regions.tsv','distinguish.tsv',
                 'replacements.tsv','uppers.tsv'):
        with (prior/name).open('rb') as f:
            expected = pins.get(f'{mode}/{name}',basepins.get(f'capacity/{mode}/{name}'))
            check(expected==file_digest(f,'sha256').hexdigest(), 'changed '+name)
        if name not in ('exact-marks.tsv', 'exact-bounds.tsv', 'regions.json','uppers.tsv'):
            with (native/name).open('rb') as f:
                check(expected == file_digest(f,'sha256').hexdigest(), 'changed input '+name)
    check(read(prior,'uppers.tsv')[:-1] == read(native,'uppers.tsv')[:-1], 'changed previous panel')
    records = []
    manifest = {}
    policies = Counter()
    total = [0]*6
    restricted = optimal_total = 0
    for meta,before,old,row,detail in zip(read(prior,'distinguish.tsv'),read(prior,'exact-bounds.tsv'),
            read(prior,'exact-marks.tsv'),read(native,'exact-bounds.tsv'),read(native,'exact-marks.tsv'),strict=True):
        b,c = int(row['box']),int(row['class'])
        for key in old:
            check(old[key]==detail['a19_upper' if key=='upper' else key], 'changed '+key)
        for key in ('box','class','ways','intersection'):
            check(before[key]==row[key], 'changed '+key)
        check(detail['upper']==row['exact'] and int(row['best'])==min(int(row['intersection']),int(row['exact'])),
              'changed minimum')
        if b in TARGET:
            after,optimal,nt,nq,bills = classification(meta, row, detail, manifest)
            policies.update(bills)
        else:
            check(detail['fourth_events']=='-' and old['upper']==detail['upper'], 'off panel change')
            optimal = int(old['upper'])
            after = [optimal]*5
        optimal_total += int(row['ways'])*min(int(row['intersection']),optimal)
        line = [int(row['ways'])*min(int(row['intersection']),v) for v in [int(old['upper']),*after]]
        if b in TARGET:
            records.append((mode,b,c,int(detail['selections']),nt,nq,*line))
        total = [x+y for x,y in zip(total,line,strict=True)]
        restricted += line[-1] if b in ORIGINAL else line[0]
    check(total[0]==int(json.loads((prior/'regions.json').read_text())['upper']) and
          total[-1]==int(json.loads((native/'regions.json').read_text())['upper']), 'wrong aggregate')
    print(mode, total, restricted, optimal_total, policies, flush=True)
    check(len(manifest)==34, 'wrong class count')
    if helper:
        physical(data,prior,manifest,helper,original_only)
    output.mkdir(exist_ok=True,parents=True)
    header = 'a19 cubic conditioned3 fourth conditioned4 best'
    table(output/f'd6-fourth-{mode}.tsv','mode box class selections gated3 gated4 '+header,records)
    table(output/f'd6-total-{mode}.tsv','mode '+header+' original_six envelope fraction',
          [(mode,*total,restricted,optimal_total,ratio(total[-1],total[0]))])
    table(output/f'd6-policies-{mode}.tsv','mode policy buckets',[(mode,k,v) for k,v in sorted(policies.items())])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('mode', choices=['reroot','palette'])
    p.add_argument('native', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--shapes', type=Path, help='independent colored-signature enumerator')
    p.add_argument('--original-only', action='store_true', help='reconstruct raw terms in the six original classes')
    a = p.parse_args()
    if a.original_only and not a.shapes:
        p.error('--original-only requires --shapes')
    audit(a.data,a.native,a.mode,a.output,a.shapes,a.original_only)
