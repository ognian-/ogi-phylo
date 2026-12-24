"""Frozen synthetic panel. Enumerate *all* resolutions for each development
seed and each held input. The product construction has a separate check.
"""
from argparse import ArgumentParser
from collections import Counter
import csv
from functools import cache
from hashlib import sha256
from pathlib import Path
from random import Random

from a13_response_junction import Fitch
from optimal import check
from s31_census import save
from s31_census_core import (DNA, World, ids, links, pooled, price, split, trees)
from u29_region import encode, nn, nodes, pair

LOCK = "2b77e9b1f1018a20cdec00bf8764ef1d8c126c624d835f1af00385361e49a2a2"
HEADER = "case split n sites ua tips start score optimum count components pooled"
PILOTS = {"four": ("AAA", "AAC","ACA","CAC","CCG"),
          "cycle": ("AA", "AC", "CA", "CG", "GC", "GG"),
          "four-binary": ("AAAA", "CCCA","CCAC","AACA","AAAC"),
          "five-binary": ("AA", "CC","CC","CA","AC","AA")}
SAMPLES = (("unique_trap",4,"all"), ("unique_trap",2,"distinct"),
           ("strict_trap",2,"distinct"), ("pairs",2,"distinct"),
           ("combined",2,"distinct"), ("island_pool",4,"distinct"),
           ("island_pool",2,"twins"), ("island_pool",4,"ancestor"))
PLANTS = (("four", "four", 1), ("cycle", "four", 1),
          ("cycle", "four-binary", 2), ("cycle", "cycle", 1))


def records(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def assert_lock(root):
    check(sha256(Path(__file__).with_name("s31_census.txt").read_bytes()).hexdigest() ==
          sha256((root/"protocol.txt").read_bytes()).hexdigest() == LOCK, "changed study")


def shuffle(n, seed):
    rng = Random(seed)
    t = (1,)
    for j in range(1, n):
        branch = list(nodes(t))[rng.randrange(2*j-1)]
        def grow(x):
            if x == branch:
                return pair(x, (1 << j,))
            if not x[0] & branch[0]:
                return x
            return pair(grow(x[1]), grow(x[2]))
        t = grow(t)
    return t


def held():
    for n in (7,8,9):
        for w,k in ((6,2),(8,3),(10,4),(12,4)):
            rng = Random(f"S31/held/{n}/{w}")
            rows = ("A"*w, *("".join(DNA[rng.randrange(k)] for _ in range(w)) for _ in range(n)))
            yield f"random-{n}-{w}", rows, shuffle(n, f"S31/start/{n}/{w}")


def planted(a, b, markers):
    width = len(a[0])+len(b[0])+2*markers
    return ("A"*width, *(x+b[0]+"C"*markers+"A"*markers for x in a[1:]),
            *(a[0]+y+"A"*markers+"C"*markers for y in b[1:]))


def shift(t, bits):
    if len(t) == 1:
        return (t[0] << bits,)
    return pair(shift(t[1],bits), shift(t[2],bits))


def exhaustive(rows):
    """Stream full binary trees organized by root split.

    Cache only small proper subtrees. There is no profile merger, pruning
    threshold or label-dependent control flow in the enumeration.
    """
    n = len(rows)-1
    f = Fitch([[1 << DNA.index(s) for s in site] for site in zip(*rows, strict=True)])
    join = f.join
    ua = f.leaves[0]

    def stream(m):
        for a,b in split(m):
            if a.bit_count() < b.bit_count():
                a,b = b,a
            right = children(b)
            for x,i,s in children(a):
                for y,j,t in right:
                    z,c = join(x,y)
                    yield z,c+i+j,pair(s,t)

    @cache
    def saved(m):
        if not m & (m-1):
            return ((f.leaves[m],0,(m,)),)
        return tuple(stream(m))

    def children(m):
        return saved(m) if m.bit_count() <= 7 else stream(m)

    hist = Counter()
    best, winners = 10**9, set()
    for a,b in split((1 << n)-1):
        if a.bit_count() < b.bit_count():
            a,b = b,a
        right = children(b)
        for x,i,s in children(a):
            for y,j,t in right:
                z,c = join(x,y)
                score = i+j+c+join(ua,z)[1]
                hist[score] += 1
                if score <= best:
                    if score != best:
                        best, winners = score, set()
                    winners.add(pair(s,t))
    saved.cache_clear()
    check(hist.total() == trees(n) and len(winners) == hist[best], "incomplete enumeration")
    return hist, winners


def rows_for(case, group, rows, start, hist, winners):
    n = len(rows)-1
    best = min(hist)
    check(all(price(rows, t) == best for t in winners), "unverified winner")
    components = links(winners)
    for block in components:
        for t in block:
            check(not set(nn(t)) & (winners-block), "component bridge")
    fields = case, group, n, len(rows[0]), rows[0], ",".join(rows[1:]), encode(start)
    return (*fields, price(rows,start), best, len(winners), len(components), pooled(winners))


def small_panel(dest):
    first = {(r["event"], int(r["bound"]), r["rows"]):r
             for r in records(dest/"s31-census-first.tsv")}
    worlds = {k:World(k) for k in (4,5)}
    parents = {}
    for case, rows in PILOTS.items():
        result = exhaustive(rows)
        start = min(result[1])
        parents[case] = result
        yield case, rows, start, result
    for event,bound,kind in SAMPLES:
        r = first[event,bound,kind]
        rows = (r["ua"], *r["tips"].split(","))
        world = worlds[len(rows)-1]
        hist, winners = exhaustive(rows)
        start = min(winners)
        if event.endswith("trap"):
            sink = world.from_rows(rows)[2]
            start = world.trees[next(ids(sink))]
            check(min(hist) < price(rows, start) < min(price(rows, t) for t in nn(start)), "bad trap")
        yield f"{event.replace('_','-')}-{bound}-{kind}", rows, start, (hist,winners)
    for world in worlds.values():
        world.close()
    for i,(a,b,k) in enumerate(PLANTS):
        left, right = PILOTS[a], PILOTS[b]
        rows = planted(left, right, k)
        hist, winners = exhaustive(rows)
        first_h, first_w = parents[a]
        other_h, other_w = parents[b]
        exact = {pair(s,shift(t,len(left)-1)) for s in first_w for t in other_w}
        check(min(hist) == min(first_h)+min(other_h)+2*k and winners == exact, "failed plant")
        start = (pair(min(first_w), shift(min(other_w),len(left)-1)) if i in (0,3)
                 else shuffle(len(rows)-1, f"S31/plant/{i}"))
        yield f"planted-{i}", rows, start, (hist,winners)


def run(dest):
    assert_lock(dest)
    panel, tables, literal = [], [], []

    def store(case, group, rows, start, result):
        hist, winners = result
        panel.append(rows_for(case, group, rows, start, hist, winners))
        tables.extend((case, k, v) for k,v in sorted(hist.items()))
        literal.extend((case,j,encode(t)) for j,block in enumerate(links(winners)) for t in sorted(block))
        print(case, hist.total(), *panel[-1][-5:], flush=True)

    for name,rows,start,result in small_panel(dest):
        store(name, "ordinary", rows, start, result)
    for name,rows,start in held():
        store(name, "held", rows, start, exhaustive(rows))
    check(len(panel) == len({t[0] for t in panel}) == len({t[4:6] for t in panel}) == 28, "panel size")
    save(dest/"s31-census-walk.tsv", HEADER, panel)
    save(dest/"s31-census-histogram.tsv", "case score trees", tables)
    save(dest/"winners.tsv", "case component tree", literal)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("dest", type=Path)
    run(cli.parse_args().dest)
