"""Price a second junction inside the mixed branch of a first junction."""
from collections import Counter
from itertools import combinations
from functools import cache
import json
from a22_d2 import encode, text, invoke

from a18_d2 import trees
from a20_d2_once import setup
from a21_joint import colors, joint
from a23_joint_mixed import basis, check, mixed_sites
from a25_joint_profile import source


def product(a, b):
    result = Counter()
    for (x,y), u in a.items():
        for (z,w), v in b.items():
            result[x+z,y+w] += u*v
    return result


def scalar(junction):
    n, _, _ = junction
    raw, _ = joint(junction, [(0, 0)], 512, 0, 0)
    check(sum(raw.values()) == trees(n), 'scalar volume')
    return Counter({c:v for (c,i,j), v in raw.items()})


def project(row, principal, child, used):
    """First discharge all compulsory mixed branches at the principal junction.

    For a nested refinement, replace one compulsory change in its specific
    mixed branch by the price on pure incident branches inside it.
    """
    top = mixed_sites(row, principal)
    slots = dict(row['parts'])[principal]
    junior = dict(row['parts'])[child]
    selected = {}
    for site, data in mixed_sites(row, child).items():
        color, x, y, both, options = data
        # The exterior is mixed. The projected terminals stay on the
        # interior side of the edge attaching this child to the rest.
        if (x | y) >> len(junior) or site in used:
            continue
        if site in top:
            # No traversal of the edge shared with the upper junction.
            # Reuse only a compulsory path on this very branch.
            if child not in slots or not top[site][3] >> slots.index(child) & 1:
                continue
        selected[site] = data
        used.add(site)
    return selected


def refine(row, part, chosen):
    # Make the old credit an explicit high digit. Each new site has its
    # own bit even when the same alignment column is priced at the parent.
    children = dict(row['parts'])[part]
    n = len(children)
    old = setup(row)[part]
    radix = 1+len(chosen)
    base = len(row['probes'])
    extra = {}
    for j, (site, (_, x, y, _, options)) in enumerate(chosen.items()):
        for cut in options:
            t = sum(1 << i for i,v in enumerate(children) if cut & v)
            check(sum(v for i,v in enumerate(children) if t >> i & 1) == cut, 'partial clade')
            extra[t] = extra.get(t, 0) | 1 << (base*radix+j)
    grants = {k:sum(v << (j*base) for j in range(radix)) for k,v in old[2].items()}
    for k,v in extra.items():
        grants[k] = grants.get(k, 0) | v
    # Select a pivot at which no two disjoint clades give the same site.
    full = (1 << (n+1))-1
    def flipped(i, x):
        return x ^ full if x >> i & 1 else x
    def eligible(i):
        return all(not p & q or flipped(i,x) & flipped(i,y)
                   for (x,p),(y,q) in combinations(grants.items(), 2))
    pivot = min((i for i in range(n+1) if eligible(i)),
                key=lambda i: sum(flipped(i,x).bit_count() for x in grants))
    current = n, pivot, grants
    distribution = scalar(current)
    expanded = Counter({(c//radix,len(chosen)-c%radix):v for c,v in distribution.items()})
    previous = scalar(old)
    check(Counter({c:sum(v for (k,_),v in expanded.items() if k == c)
                   for c,_ in expanded}) == previous, 'wrong old projection')
    return expanded, current


def score(chosen, summary, junction, indices, chart, tool):
    """Carry both small Fitch costs through the split grants at once."""
    n = junction[0]
    marks = [chosen[i][1:3] for i in indices]
    hi = [min(x.bit_count(),y.bit_count()) for x,y in marks]
    labels, events = encode(junction, marks)
    cap = sum(i+(t.bit_count()) for c,t,i in events)
    check(cap <= 255, 'credit capacity')
    if tool:
        request = text(labels, events, *hi, cap, True, mib=512)
        raw, work = invoke(tool, request)
        print(chart.name, work, flush=True)
        chart.write_text(json.dumps([[*q,v] for q,v in sorted(raw.items())])+'\n')
    else:
        items = json.loads(chart.read_text())
        raw = Counter({tuple(v[:-1]):v[-1] for v in items})
        check(len(items) == len(raw) and min(raw.values()) > 0, 'bad small chart')
    radix = len(chosen)+1
    previous, out = Counter(), Counter()
    for (u,i,j),value in raw.items():
        check(min(i,j) >= 1 and u%radix >= int(i==1)+int(j==1), 'missing separation')
        c, deficit = u//radix, len(chosen)-u%radix
        previous[c,deficit] += value
        out[c,deficit+max(0,i-2)+max(0,j-2)] += value
    check(previous == summary and sum(out.values()) == trees(n), 'score margin')
    return out


def select(chosen, n):
    def size(k):
        _,x,y,_,_ = chosen[k]
        return min(x.bit_count(), y.bit_count())
    for i,j in sorted(combinations(chosen, 2), key=lambda t: -sum(size(u) for u in t)):
        if size(i) + size(j) <= 4 or max(size(i),size(j)) > 6:
            continue
        try:
            colors(n, [chosen[k][1:3] for k in (i,j)])
        except ValueError:
            continue
        return i,j
    return ()


@cache
def secondary(data, b, out, tool=None):
    row, stages = source(data,b)
    original, _ = basis(data,b)
    parent = stages[0]['mark'][0]
    mixed = mixed_sites(original,parent)
    check(row['target'] == original['target']+len(mixed), 'wrong activation')
    additions = sum(t[3].bit_count()-1 for t in mixed.values())
    used, detail = set(), []
    coarse = precise = Counter({(0,additions):1})
    for index,(part, branches) in enumerate(original['parts']):
        if part == parent:
            continue
        chosen = project(original,parent,part,used)
        summary, joint_input = refine(original,part,chosen)
        indices = select(chosen,len(branches))
        chart = out/f'minor-{b}-{index}.json'
        joint_scores = score(chosen,summary,joint_input,indices,chart,tool) if indices else summary
        detail.append((len(branches),tuple(chosen),tuple(s for s in chosen if s in mixed),indices))
        coarse = product(coarse,summary)
        precise = product(precise,joint_scores)
    return used, additions, detail, coarse, precise


def marginal(summary):
    counts = Counter()
    for (c,k),v in summary.items():
        counts[c] += v
    return counts


def divide(hist, small, factor):
    """Recover the main junction chart by exact division in the credit axis."""
    check(small[0] and factor > 0, 'singular minor histogram')
    terms = Counter()
    for (c,*key),value in sorted(hist.items()):
        v = value-sum(factor*t*terms[c-k,*key] for k,t in small.items() if k)
        count, rem = divmod(v,factor*small[0])
        check(not rem and count >= 0,'invalid chart quotient')
        if count:
            terms[c,*key] = count
    check(multiply(terms,small,factor) == hist, 'lost credit bins')
    return terms


def multiply(hist,small,factor):
    answer = Counter()
    for (c,*key),v in hist.items():
        for k,t in small.items():
            answer[c+k,*key] += v*t*factor
    return answer
