"""Exact joint histogram of the marked split count and one binary score.

The clade expansion is signed. Evaluate the mark variable at a power
of two *larger than the entire tree family*. Decode only final counts.
See publication/A21-d6.md for the argument and restrictions.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from hashlib import file_digest
from pathlib import Path

from a17_marked import ROOT, check, f, read, table
from a17_marked_pilot import distribution
from a18_marked import colors, restrictions
from a20_marked import projected


SITES = (2205, 807, 1815, 279, 813)
BOXES = (125, 126)


@cache
def rates(a,b,n,cap):
    lifts, rem = divmod(f(n),f(a+b))
    check(not rem, 'nonintegral wildcard lift')
    return tuple((x,j,q*lifts) for x,j,q in distribution(a,b) if j<=cap)


def exact(parts, edges, colors, bans=(), cap=4):
    """Count labelled skeletons by score <=cap and number of marks.

    Each entry in parts is a mandatory clade and its immediate ports.
    edges and bans are full original clades, oriented away from the stem.
    One port can itself be a required junction with a child distribution.
    """
    states = {}
    seen = set()
    root = max(parts)
    shift = f(root.bit_count()).bit_length()
    check(root+1 == 1<<(len(colors)-1) and set(colors)<={1,2,3}, 'bad ports')
    check(not (set(edges)&set(bans)) and all(w>0 for w in edges.values()), 'bad marks')
    for vertex,slots in sorted(parts.items()):
        branches = {i: states[s] if s in parts else ((colors[s.bit_length()-1],0,1),)
                    for i,s in enumerate(slots)}
        full = (1<<len(slots))-1
        rules = {}
        for side in sorted(set(edges)|set(bans)):
            if side&vertex != side or side==vertex or any(side&s==side for s in slots):
                continue
            bits = sum(1<<j for j,s in enumerate(slots) if side&s)
            if sum(s for j,s in enumerate(slots) if bits>>j&1)!=side:
                continue
            check(bits!=full and bits.bit_count()>=2 and bits not in rules, 'inconsistent edge')
            seen.add(side)
            rules[bits] = edges.get(side,0)

        @cache
        def tree(side):
            # Resolve the frontier after all maximal proper selected
            # clades have been contracted. Retain the root Fitch mask.
            answer = Counter()
            for a,b,n,d,t in forest(side,True):
                for x,c,k in rates(a,b,n,cap-d):
                    answer[x,d+c] += k*t
            if side==full:
                return tuple((*p,t) for p,t in answer.items() if t)
            m = (1<<(rules[side]*shift))-1 if rules[side] else -1
            return tuple((*p,t*m) for p,t in answer.items() if t)

        @cache
        def forest(mask, proper=False):
            if not mask:
                return ((0,0,0,0,1),)
            available = [s for s in rules if s&mask==s and (not proper or s!=mask)]
            merged = 0
            for s in available:
                merged |= s
            free = mask^merged
            if free:
                i = (free&-free).bit_length()-1
            else:
                i = min((i for i in branches if mask>>i&1),
                        key=lambda j: sum((s>>j)&1 for s in available))
            answer = Counter()
            # Either the anchor is free, or it belongs to exactly one
            # maximal selected clade. Recurse on the disjoint remainder.
            for side in [1<<i]+[s for s in available if s>>i&1]:
                left = branches[i] if side==1<<i else tree(side)
                right = forest(mask^side)
                for x,d,t in left:
                    for a,b,n,c,q in right:
                        if c+d<=cap:
                            answer[a+(x==1),b+(x==2),n+1,c+d] += t*q
            return tuple((*p,t) for p,t in answer.items() if t)

        states[vertex] = tree(full)
        check(all(t>=0 for x,d,t in states[vertex]), 'negative count')
        forest.cache_clear()
        tree.cache_clear()
    check(set(edges)<=seen and set(bans)<=seen, 'outside supported hierarchy')
    out = Counter()
    for x,d,t in states[root]:
        c = d+int(not x&colors[-1])
        if c<=cap:
            w = 0
            while t:
                out[c,w] += t&((1<<shift)-1)
                w += 1
                t >>= shift
    return out


def masks(columns,site):
    ((red,blue),) = colors(columns[site])
    return tuple(1 if red>>i&1 else 2 if blue>>i&1 else 3 for i in range(len(columns[site])))


def pinned(data):
    with (ROOT/'publication/A21-B21/d6-inputs.sha256').open() as manifest:
        for line in manifest:
            digest,name = line.split()
            with (data/name).open('rb') as source:
                check(file_digest(source,'sha256').hexdigest()==digest, 'changed '+name)
    base = data/'larch3-A20-B20.Y4qyDlQF/d6/reroot'
    for manifest,sub,files in (
            ('A20-B20/d6-fourth.sha256','reroot/',
             'exact-marks.tsv exact-bounds.tsv distinguish.tsv regions.json'),
            ('benchmark-a18-b18.sha256','capacity/reroot/',
             'regional.tsv regional-inputs.tsv regional-rules.tsv pool.tsv regions.tsv')):
        pins = dict(t.split()[::-1] for t in (ROOT/'publication'/manifest).read_text().splitlines())
        for name in files.split():
            with (base/name).open('rb') as f:
                check(pins[sub+name]==file_digest(f,'sha256').hexdigest(), 'changed '+name)
    return base


def cases(data, base):
    seen = {}
    for b,c,parts,columns,bans in projected(data,base):
        if b not in BOXES:
            continue
        edges = {s[0]:w for s,w,_ in restrictions(columns,parts,bans) if w}
        queries = {site:masks(columns,site) for site in SITES}
        key = (tuple(sorted((k,tuple(v)) for k,v in parts.items())), tuple(sorted(edges.items())),
               tuple(sorted(bans)), tuple(queries.items()))
        name = seen.setdefault(key,(b,c))
        yield b,c,name,parts,edges,bans,queries


def produce(data, output):
    base = pinned(data)
    details = {(int(r['box']),int(r['class'])):r for r in read(base,'exact-marks.tsv')}
    output.mkdir(parents=True,exist_ok=True)
    names = []
    for b,c,name,parts,edges,bans,queries in cases(data,base):
        names.append((b,c,*name))
        if (b,c)!=name:
            continue
        n = int(details[b,c]['degree'])+1
        records = []
        for legal in (0,1):
            for site,query in [(0,(1,)*(max(parts).bit_length()+1)),*queries.items()]:
                scores = exact(parts,edges,query,bans if legal else ())
                check(all(w<n or not v for (_,w),v in scores.items()), 'degree overflow')
                for t in range(5 if site else 1):
                    records.append((legal,site,t,','.join(str(scores[t,w]) for w in range(n))))
        table(output/f'rows-{b}-{c}.tsv','ban site score histogram',records)
        print('acquired',b,c,flush=True)
    check(len(names)==12, 'missing inputs')
    table(output/'menus.tsv','box class source_box source_class',names)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    produce(a.data,a.output)
