"""Independent arithmetic for a tree of optional separators.

Never construct a named tree.  Sum over a choice of pivot, subtract
adjacent pivots, then subtract adjacent positions of the signal change.
The first moments of the displayed cuts give their exact supports.
"""
from collections import Counter
from functools import cache
from itertools import product
from math import prod

from optimal import check


@cache
def resolutions(n):
    check(n>=1,"empty side")
    return prod(range(1,2*n-2,2))


def anatomy(rows, signal):
    # Independent compression: cluster tips by identical marker signatures,
    # then connect signatures at Hamming distance one.
    features = Counter()
    baseline = 0
    for j,col in enumerate(zip(*rows,strict=True)):
        if j==signal:
            continue
        if sum(x>1 for x in Counter(col).values())<=1:
            baseline += len(set(col))-1
            continue
        check(len(set(col))==2,"unsupported active character")
        features[tuple(i for i,c in enumerate(col[1:]) if c!=col[0])] += 1
    row_keys = {}
    for i,word in enumerate(rows[1:]):
        z = frozenset(k for k in features if i in k)
        row_keys.setdefault(z,[0,0])[int(word[signal]!=rows[0][signal])] += 1
    domains = sorted(row_keys,key=lambda x:(len(x),sorted(x)))
    check(not domains[0] and len(domains)==len(features)+1,"unresolved bag")
    count = len(domains)
    marks = [0]*count
    strength = [0]*count
    parent = [-1]*count
    below = [[] for _ in domains]
    for j,z in enumerate(domains):
        if j:
            (v,) = (v for v,x in enumerate(domains[:j]) if x<z and len(x)+1==len(z))
            parent[j] = v
            below[v].append(j)
            word, = z-domains[v]
            marks[j] = sum(1<<i for i in word)
            strength[j] = features[word]
    return (marks,strength,parent,below,tuple(tuple(row_keys[s]) for s in domains),
            len(domains)+sum(strength)+baseline)


def families(top, below, strength, limit):
    def region(v):
        if not below[v]:
            yield (v,),()
            return
        def extend(i,inside,boundary):
            if i==len(below[v]):
                yield inside,boundary
                return
            w = below[v][i]
            yield from extend(i+1,inside,(*boundary,w))
            if strength[w]==1 and len(inside)<limit:
                for a,b in region(w):
                    if len(a)+len(inside)<=limit:
                        yield from extend(i+1,inside+a,boundary+b)
        yield from extend(0,(v,),())
    yield from region(top)


def sum_mass(rows, signal, *, limit=None, forbid=(), force=(), track=False):
    """Output mass, support counter, histogram of omitted marker sets and diagnostics.

    limit bounds connected components in *vertices*. Keys of the histogram
    are tuples of displayed marker masks.  Use track on small trees only.
    """
    marks,weight,parent,below,sizes,score = anatomy(rows,signal)
    m = len(marks)
    limit = limit or m
    # Values 0/1 permit an incoming color. Value 2 permits *both*
    # separately and indicates one tree occupying their intersection.
    values = {}
    stats = Counter()
    for top in reversed(range(m)):
        count = [0,0,0]
        support = [Counter() for _ in count]
        hist = [Counter() for _ in count]
        for group,ports in families(top,below,weight,limit):
            if any(marks[w] in forbid for w in ports):
                continue
            if any(marks[w] in force for w in group[1:]):
                continue
            stats["segments"] += 1
            degree = Counter(parent[w] for w in group[1:])
            degree.update(group[1:])
            origin = (top,*(parent[w] for w in ports))
            for labels in product(range(3),repeat=len(origin)):
                flips = [v for v,l in zip(origin,labels,strict=True) if l==2]
                if len(set(flips))>1:
                    continue
                args = [(v,c) for v,c in zip(ports,labels[1:],strict=True)]
                amounts = [values[t][0] for t in args]
                if not all(amounts):
                    continue
                extras = Counter(zip(origin,labels,strict=True))

                def arrangements(v,base):
                    return prod(resolutions(sizes[v][c]+degree[v]+extras[v,c]-int(not base))
                                for c in (0,1))
                neutral = 1
                if len(group)>1:
                    neutral = prod(arrangements(v,False) for v in group)
                def pivot(v):
                    base = arrangements(v,True)
                    if len(group)==1:
                        return base
                    return neutral//arrangements(v,False)*base

                # At fixed port colors, count all orientations less pairs
                # of adjacent pivots separated by a common split.  With
                # moving ports a single pivot is forced by their signature.
                if not flips:
                    raw = sum(map(pivot,group))
                    overlap = (len(group)-1)*neutral
                    coefficient = raw-overlap
                else:
                    raw = overlap = 0
                    coefficient = -resolutions(len(flips))*pivot(flips[0])
                stats["terms"] += 1
                total = coefficient*prod(amounts)
                if top==0 and labels[0]==0:
                    stats["pivot_raw"] += raw*prod(amounts)
                    stats["pivot_duplicate"] += overlap*prod(amounts)
                    stats["moving_duplicate"] += -min(total,0)
                c = labels[0]
                count[c] += total
                for state,amount in zip(args,amounts,strict=True):
                    support[c][marks[state[0]]] += total
                    for k,x in values[state][1].items():
                        support[c][k] += x*(total//amount)
                if track:
                    for assignment in product(*(values[a][2].items() for a in args)):
                        key = tuple(sorted([marks[j] for j in ports]+
                                           [v for keys,_ in assignment for v in keys]))
                        hist[c][key] += coefficient*prod(b for _,b in assignment)
        # Add each valid incoming label to the union and subtract each
        # adjacent transition. A tree with both entry labels was counted
        # twice and lost exactly one adjacent pair moving the entry port.
        # Equivalently, the intersection is the negated entry-2 row.
        count[2] *= -1
        for counter in (support[2],hist[2]):
            for k in counter:
                counter[k] *= -1
        for c in (0,1,2):
            check(0<=count[c] and (c!=2 or count[c]<=min(count[:2])),"negative intersection")
            check(all(0<=v<=count[c] for v in support[c].values()),"invalid support")
            if track:
                check(all(x>=0 for x in hist[c].values()) and sum(hist[c].values())==count[c],
                      "histogram disagreement")
            values[top,c] = count[c],support[c],hist[c]
    result = values[0,0]
    check(stats["pivot_raw"]-stats["pivot_duplicate"]-stats["moving_duplicate"]==result[0],
          "missing duplicate correction")
    return score,*result,stats
