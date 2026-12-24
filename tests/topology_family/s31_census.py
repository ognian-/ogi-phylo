"""Enumerate character multisets modulo tip permutations, preserving multiplicity.

The leading position is the UA. Independent symbol renaming turns a column
into a set partition. Column order is immaterial. Rows other than the UA
permute together across all columns. See s31_census_verify.py for the
independent named-tree and orbit checks.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations, permutations
from math import comb, factorial
from pathlib import Path

from optimal import check
from s31_census_core import EVENTS, World, alignment, normalized, relation

# Disjoint layers. Include every column, even the all-A site, so the
# classification by row equality remains exact at fixed total width.
LAYERS = ((3, 4, 1, 5),
          (4, 4, 1, 5), (4, 2, 6, 8),
          (5, 4, 1, 4), (5, 2, 5, 6),
          (6, 4, 1, 3), (6, 2, 4, 5),
          (7, 4, 1, 2), (7, 2, 3, 3))
STATS = ("instances", "optimal_trees", "components", "admitted", "mispriced", *EVENTS)
HEADER = "n bound sites actual active relation repeated measure "+" ".join(STATS)
ORBIT = "n bound sites patterns active_patterns orbits named fixed_sum max_stabilizer digest"
MIN = "event bound rows n sites actual active ua tips price wins components largest clades pooled traps"
LEDGER = "n bound sites actual active relation repeated orbit names price count components largest clades pooled traps flags"
KINDS = ("all", "distinct", "twins", "ancestor", "both")
NAMES = ("clades", "pooled", "islands", "separate", "combined", "connected_pool",
         "island_pool", "pairs", "two_rules", "strict_trap", "unique_trap")


def tsv(f, record):
    f.write("\t".join(map(str, record))+"\n")


def save(path, columns, rows):
    with path.open("w") as f:
        print(columns.replace(" ", "\t"), file=f)
        for record in rows:
            check(len(columns.split()) == len(record), "wrong width for "+path.name)
            tsv(f, record)


def alphabet(n, k):
    def generate(col=(0,), top=0):
        if len(col) > n:
            yield col
        else:
            for x in range(min(k, top+2)):
                yield from generate(col+(x,), max(x, top))
    yield from generate()


def informative(col):
    return sum(k > 1 for k in Counter(col).values()) >= 2


def shape(col):
    counts = Counter(col)
    return counts.pop(0), tuple(sorted(counts.values()))


def burnside(images, widths):
    """Fixed multisets of a permutation have constant weights on its cycles."""
    n = len(images)
    result = Counter()
    d = max(widths)
    cycles = Counter()
    for permutation in zip(*images, strict=True):
        lengths = Counter()
        seen = bytearray(n)
        for x in range(n):
            if seen[x]:
                continue
            k = 0
            while not seen[x]:
                seen[x] = 1
                k += 1
                x = permutation[x]
            if k <= d:
                lengths[k] += 1
        cycles[tuple(sorted(lengths.items()))] += 1
    for inventory, freq in cycles.items():
        ways = [1]+[0]*d
        for size, copies in inventory:
            for _ in range(copies):
                for i in range(size, d+1):
                    ways[i] += ways[i-size]
        result.update({k: freq*ways[k] for k in widths})
    return result


class Action:
    """Only equal shapes can exchange positions in a sorted column list."""
    def __init__(self, n, k):
        self.n, self.k = n, k
        self.columns = sorted(alphabet(n,k), key=lambda c: (shape(c), c))
        self.active = [int(informative(c)) for c in self.columns]
        self.colors = [max(c)+1 for c in self.columns]
        self.dup = [sum(1 << i for i,(p,q) in enumerate(combinations(c[1:], 2)) if p == q)
                    for c in self.columns]
        self.ua = [sum(1 << i for i,x in enumerate(c[1:]) if x == 0) for c in self.columns]
        blocks = defaultdict(list)
        for j,c in enumerate(self.columns):
            blocks[shape(c)].append(j)
        self.groups = tuple(map(tuple, blocks.values()))
        order = list(permutations(range(1, n+1)))
        self.group = range(len(order))
        idx = {c:j for j,c in enumerate(self.columns)}
        self.images = [tuple(idx[normalized((0, *(c[i] for i in p)))] for p in order)
                       for c in self.columns]
        check(all(set(self.images[b[0]]) == set(b) for b in self.groups), "broken orbit")

    def multiset(self, limit):
        """One representative per orbit and its stabilizer order.

        Extend shapes in lexicographic order. Within each shape reject an
        extension whose sorted multiset is reducible under the stabilizer
        of the previous shapes. A reducible prefix remains reducible after
        adjoining larger columns, so no rejected prefix needs descendants.
        """
        images, groups = self.images, self.groups

        def extend(prefix, group_id, perms):
            for i in range(group_id, len(groups)):
                block = groups[i]
                def family(word, lo):
                    for j in block[lo:]:
                        value = word+(j,)
                        same = []
                        if word:
                            for p in perms:
                                alt = tuple(sorted(images[c][p] for c in value))
                                if alt < value:
                                    break
                                if alt == value:
                                    same.append(p)
                            else:
                                code = prefix+value
                                yield code, len(same)
                                if len(code) < limit:
                                    yield from family(value, j-block[0])
                                    yield from extend(code, i+1, same)
                        else:
                            row = images[j]
                            for p in perms:
                                if row[p] < j:
                                    break
                                if row[p] == j:
                                    same.append(p)
                            else:
                                code = prefix+value
                                yield code, len(same)
                                if len(code) < limit:
                                    yield from family(value, j-block[0])
                                    yield from extend(code, i+1, same)
                yield from family((), 0)
        yield from extend((), 0, self.group)


def record(first, events, signature, best, record):
    for event in events:
        if event == "tie":
            continue
        for key in signature:
            name = (event, *key)
            if name not in first or best < first[name][0]:
                first[name] = best, record


def layer(world, k, lo, hi, ledger, stats, first):
    n = world.n
    action = Action(n, k)
    widths = range(lo, hi+1)
    group = factorial(n)
    orbits, named, high = Counter(), Counter(), Counter()
    sums = {w:sha256() for w in widths}
    vectors = [world.vectors(c) for c in action.columns]
    check(all((len(set(v[0].to_bytes(world.count, "little"))) > 1) == bool(use)
              for v,use in zip(vectors,action.active,strict=True)), "inactive pattern drift")
    for code, stabilizer in action.multiset(hi):
        w = len(code)
        if w < lo:
            continue
        copies, rem = divmod(group, stabilizer)
        check(not rem, "invalid stabilizer")
        orbits[w] += 1
        named[w] += copies
        high[w] = max(high[w], stabilizer)
        score, winners, sink, parts, largest, hints, mixed, flags = world.analyse([vectors[c] for c in code])
        count = winners.bit_count()
        dup = ua = -1
        for c in code:
            dup &= action.dup[c]
            ua &= action.ua[c]
        actual = max(action.colors[c] for c in code)
        active = sum(action.active[c] for c in code)
        kind = relation(dup, ua)
        repeat = int(len(set(code)) < w)
        tag = n, k, w, actual, active, kind, repeat
        quantities = count, parts, mixed, mixed-count, *(int(e in flags) for e in EVENTS)
        for label, weight in (("canonical",1),("named",copies)):
            line = stats[(*tag,label)]
            line[0] += weight
            for j,v in enumerate(quantities, 1):
                line[j] += v*weight
        rows = alignment([action.columns[c] for c in code])
        names = ",".join(rows)
        rec = (n, w, actual, active, rows[0], ",".join(rows[1:]), score, count, parts,
               largest, hints, mixed, sink.bit_count())
        signature = tuple((bound, mode) for bound in range(max(2,actual), 5) for mode in ("all",kind))
        record(first, flags, signature, (n,w,actual,-active,names), rec)
        fields = (*tag,copies,names,score,count,parts,largest,hints,mixed,sink.bit_count(),
                  ",".join(sorted(flags)) or "-")
        text = "\t".join(map(str,fields))+"\n"
        ledger.write(text)
        sums[w].update(text.encode())
    fixed = burnside(action.images, widths)
    for w in widths:
        check(named[w] == comb(len(vectors)+w-1, w), "wrong named total")
        check(orbits[w]*group == fixed[w], "wrong orbit total")
        line = (n,k,w,len(vectors),sum(action.active),orbits[w],named[w],fixed[w],
                high[w],sums[w].hexdigest())
        print("verified",*line[:-1],flush=True)
        yield line


def census(dest, layers=LAYERS):
    dest.mkdir(exist_ok=True)
    stats = defaultdict(lambda: [0]*len(STATS))
    first, orbits = {}, []
    world = None
    with (dest/"orbits.tsv").open("w") as f:
        print(LEDGER.replace(" ", "\t"), file=f)
        for n,k,lo,hi in layers:
            if world is None or n != world.n:
                if world is not None:
                    world.close()
                world = World(n)
            print("layer", n, k, lo, hi, flush=True)
            orbits.extend(layer(world,k,lo,hi,f,stats,first))
            f.flush()
            save(dest/"s31-census-orbits.tsv",ORBIT,orbits)
            save(dest/"s31-census-summary.tsv",HEADER,
                 [(*tag,*line) for tag,line in sorted(stats.items())])
            save(dest/"s31-census-first.tsv", MIN,
                 [(*key,*r[1]) for key,r in sorted(first.items())])
    world.close()


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("dest", type=Path)
    census(cli.parse_args().dest)
