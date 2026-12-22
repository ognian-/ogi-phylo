"""Literal-tree controls, disjoint supports and independent price replay."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from math import comb
from pathlib import Path
from random import Random
from a15_marked_oracle import trees, sides
from a15_marked import Fitch, contract, inputs, profiles
from a21_marked import ROOT, pinned, read, check
from a21_marked_control import score, must_fail
from a23_marked_pair import Engine, polynomial
from a23_marked_prices import charge, labels, key
from a23_marked_input import menus, PAIR, TARGET, EXTRA, TRANSFER


def tiny(library):
    parts = {63:tuple(1<<j for j in range(6)),255:(63,64,128)}
    edges = {3:2,5:4,24:1,40:1,15:3,39:2,31:2,56:1,127:2,192:1}
    named = [tree for t in trees(63) for tree in ((t,(64,128)),((t,64),128),((t,128),64))]
    check(len(named)==2835,'wrong tiny family')
    cases = []
    rng = Random(23)
    for i in range(6):
        x,y = (tuple(rng.randint(1,2+(i%2)) for _ in range(9)) for j in range(2))
        if i==0:
            x,y = (1,1,1,2,2,2,1,2,1),(1,2,1,2,1,2,1,2,2)
        for bans in (set(),{6,48,23,191}):
            joint = Counter()
            for tree in named:
                present = set(sides(tree)[1])
                if bans&present:continue
                w = sum(v for s,v in edges.items() if s in present)
                joint[w,score(tree,x),score(tree,y)] += 1
            cases.append((bans,tuple(zip(x,y)),joint))
    paid = 0
    for cap,p,q in ((0,1,1),(3,1,1),(5,3,1),(5,1,2)):
        for clipped in (False,True):
            engine = Engine(library,cap,clipped,(p,q))
            for bans,pair,joint in cases:
                expected = Counter()
                for (w,x,y),v in joint.items():
                    e = p*max(0,x-2)+q*max(0,y-2)
                    if e<=cap:
                        axes = (min(2,x),min(2,y),e) if clipped else (x,y,0)
                        expected[w,*axes] += v
                        paid += int(e>0)
                for reverse in (True,False):
                    actual = polynomial(engine,parts,edges,bans,pair,reverse)
                    check(expected==actual,'joint Sankoff disagreement')
    check(paid>0,'vacuous clipping')
    cols = {1:0b001010110,2:0b010011001,3:0b110100101}
    parts = (63,448)
    gain,used,_ = charge((),parts,cols,((63,1,2,3),(448,1,2)))
    for tree in named:
        total = sum(score(tree,[1+(cols[i]>>j&1) for j in range(9)])-2 for i in used)
        check(total>=gain,'violated disjoint-cell lower bound')
    must_fail(lambda:charge((),parts,cols,((63,1,2),(63,1,3))))
    must_fail(lambda:charge((),parts,cols,((511,1,2),)))
    print('tiny families',len(named),'cases',len(cases)*16,'positive cells',paid)


def partition(data,root,base):
    n, cols, boxes, _, cut = inputs(data/'larch3-r21.e5SIe8JE',data/'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    regions = profiles(base,fitch)
    masks = {}
    out = {}
    for r in read(root/'packing','cells.tsv'):
        b,c = key(r)
        if b not in masks:
            ports,parts,_ = contract(boxes[b],n,cut,regions[b],fitch)
            owners = Counter()
            for j in range(len(ports)):
                owner = min((p for p in parts if p>>j&1),key=int.bit_count)
                owners[owner] |= 1<<j
            owners[max(parts)] |= 1<<len(ports)
            masks[b] = sorted(owners.values())
        check(sorted(t for t in labels(r['cells']) if t)==masks[b],'changed junction')
        out[b,c] = r
    return out


def hamming(rows,winner,col):
    local = winner['plan'].startswith('0.')
    full = (1<<int(col['labels']))-1
    cells = set(labels(col['cells'])) if local else {full}
    masks = dict(tuple(map(int,t.split('/'))) for t in col['sites'].split(','))
    sites = set(labels(winner['sites']))
    support = {(s,k) for k in cells for s in sites if 0<(masks[s]&k)<k}
    value = -2*len(sites)
    for r in rows:
        k = int(r['cell'])
        ids = labels(r['sites'])
        for s in ids:
            check((s,k) in support,'duplicated charge')
            support.remove((s,k))
        words = {sum(((masks[s]>>j)&1)<<i for i,s in enumerate(ids)) for j in range(k.bit_length()) if k>>j&1}
        # Check component representatives by pairwise Hamming distances.
        owner = {x:x for x in words}
        for u,v in combinations(words,2):
            if (u^v).bit_count()==1:
                a,b = owner[u],owner[v]
                if a!=b: owner = {t:a if c==b else c for t,c in owner.items()}
        selected = labels(r['isolated'])
        names = {owner[v] for v in selected}
        check(len(names)==len(selected) and (not names or len(set(owner.values()))>1),
              'broken component certificate')
        for u,v in combinations(words,2):
            if owner[u]!=owner[v] and owner[u] in names and owner[v] in names:
                check((u^v).bit_count()>=3,'shared neighbor')
        size = len(words)+len(names)-1
        check(len(words)==int(r['rank']) and size==int(r['minimum']),'wrong Hamming charge')
        value += size
    check(value+len(support)==int(winner['gain']),'wrong net charge')


def dual(hist,k,events):
    # Every positive unit cost is a candidate dual multiplier.
    k = max(0,k)
    best = sum(hist[k:])
    if k<2:return best
    v = 0
    for h,z in enumerate(sorted(events)[:16],1):
        v += z
        costs = [max(0,k+h-w)*comb(w,2) for w in range(k,len(hist))]
        mass = hist[k:]
        for t in set(costs)-{0}:
            upper = (v+sum(n*max(0,t-q) for q,n in zip(costs,mass)))//t
            best = min(best,upper)
    return best


def verify_prices(root,output,base,cells,expand):
    grouped = defaultdict(list)
    for r in read(output,'d6-groups.tsv'):
        grouped[key(r),r['plan']].append(r)
    specs = {}
    sources = {}
    for folder in ([root,root/'next',root/'transfer'] if expand else [root]):
        for r in read(folder/'source','menus.tsv'):
            sources[key(r)] = (folder,int(r['source_box']),int(r['source_class']))
        for b,c,parts,edges,bans,queries in menus(folder/'source'):
            specs[folder,b,c] = set(queries)
    @cache
    def load(folder,b,c):
        rows = read(folder/'control',f'rows-{b}-{c}-1.tsv')
        scores = {(int(r['site']),int(r['score'])):labels(r['histogram']) for r in rows}
        pair = 'full34' if b==34 else 'full5'
        joints = defaultdict(Counter)
        if b in TRANSFER:return scores,joints
        for r in read(folder/pair,f'rows-{b}-{c}.tsv'):
            w,x,y,e,v = map(int,r.values())
            joints[w][max(0,x-2),max(0,y-2)] += v
        return scores,joints

    @cache
    def prefix(row,k,used,mode):
        src = sources[row]
        scores,joints = load(*src)
        sites = specs[src]-set(used)
        b,_ = row
        total = 0
        for w,limit in enumerate(scores[0,0]):
            if w<k: continue
            def size(i,t):return sum(scores[i,j][w] for j in range(t+1))
            options = []
            marginal = {i:[size(i,t) for t in (2,3,4)] for i in sites}
            def other(chosen):return [z for s in sites-chosen for z in marginal[s]]
            options.append(other(set()))
            if mode!='marginal' and set(PAIR[b])<=sites:
                cap = 3 if mode=='three' or b in (34,35) else 5
                options.append(other(set(PAIR[b]))+
                               [sum(v for xy,v in joints[w].items() if sum(xy)<=t) for t in range(cap+1)])
            if mode=='deeper' and b in (34,35):
                a = len(sites&{1035,1482,2166})
                q = int(1665 in sites)
                prices = other({1035,1482,2166,1665})
                for t in range(3*(a+q)):
                    # The possible costs increase in the order (0,0),
                    # (1,0), (1,1), (2,1), ... . Each prefix ends on
                    # the CDF of exactly one of the two characters.
                    points = [(x,y) for x in range(4) for y in range(x+1) if x<=y+1 and a*x+q*y<=t]
                    x,y = points[-1]
                    prices.append(size(1035,2+x) if x==y else size(1665,2+y))
                options.append(prices)
            d = w-k
            for values in options:
                ordered = sorted(values)
                for n in range(d+1,len(values)+1):
                    limit = min(limit,sum(ordered[:n])//(n-d))
            total += limit
        return total

    ledgers = {key(r):r for r in read(base,'exact-marks.tsv')}
    prices = {key(r):r for r in read(base,'distinguish.tsv')}
    copies = {key(r):int(r['ways']) for r in read(base,'exact-bounds.tsv')}
    checked = {}
    budgets = {}
    @cache
    def upper(r,k,used,mode):
        if mode=='M2':
            used = set(used)
            events = [t.split('/') for t in ledgers[r]['mixed_events'].split(',')]
            return dual(labels(ledgers[r]['histogram']),k,[int(t[4]) for t in events if len(t)==5 and int(t[0]) not in used])
        check(mode in ('marginal','three','deeper'),'unknown pricing mode')
        return prefix(r,k,used,mode)

    for t in read(output,'d6-prices.tsv'):
        r = key(t)
        k = int(t['k'])
        plan = r,t['plan']
        info = t['sites'],t['gain']
        if plan not in checked:
            hamming(grouped[plan],t,cells[r])
            checked[plan] = info
        check(checked[plan]==info,'changed charge')
        d = int(t['excess'])
        check(k==d+int(prices[r]['base'])+int(prices[r]['questions'])-853,'wrong K')
        check(upper(r,k+int(t['gain']),labels(t['sites']),t['mode'])==int(t['price']),'mismatched price')
        check(copies[r]==int(t['ways']) and labels(ledgers[r]['excess'])[d]==int(t['copies']),
              'misweighted bin')
        for stage in labels(t['stages']):
            check(0<=stage<8 and (r,stage,d) not in budgets,'repeated bin or invalid stage')
            budgets[r,stage,d] = int(t['price'])
    rows = read(output,'d6-rows.tsv')
    old = read(ROOT/'publication/A22-B22','d6-rows.tsv')
    for t,prior in zip(rows,old,strict=True):
        r = key(t)
        check(key(prior)==r,'changed domain')
        last = int(prior['joint'])
        mass = sum(labels(ledgers[r]['histogram']))
        for j,v in enumerate(list(t.values())[3:]):
            direct = sum(n*budgets.get((r,j,d),mass) for d,n in enumerate(labels(ledgers[r]['excess'])))
            last = min(last,direct*copies[r])
            check(last==int(v),'wrong class total')
    for r,domain in zip(read(output,'d6-final.tsv'),(None,TARGET,EXTRA,TRANSFER),strict=True):
        for label in list(r)[1:]:
            check(int(r[label])==sum(int(t[label]) for t in rows if domain is None or key(t)[0] in domain),
                  'wrong panel sum')
    print('verified',len(checked),'supports',len(budgets),'bucket bounds',len(rows),'class rows')


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('library',type=Path)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--initial',action='store_true')
    a = p.parse_args()
    tiny(a.library)
    base = pinned(a.data)
    cells = partition(a.data,a.source,base)
    if not a.initial:
        n = 0
        for folder in (a.source,a.source/'next'):
            for path in (folder/'clip5').glob('rows-*.tsv'):
                check(path.read_bytes()==(folder/'swap'/path.name).read_bytes(),'axis swap disagreement')
                n += 1
        check(n==33,'missing swap checks')
        print('swapped axes',n)
    verify_prices(a.source,a.output,base,cells,not a.initial)
