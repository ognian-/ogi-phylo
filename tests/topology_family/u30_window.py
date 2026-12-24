"""Expand new fixed exteriors on U29's two input panels."""
from collections import Counter
import csv

from a13_response_junction import Fitch
from optimal import check
from u29_region import Base, PUB, Region, nodes, pair


class Window(Region):
    def __init__(self, base, span, blocks, tree):
        self.base, self.span, self.blocks, self.start = base, span, blocks, tree
        self.size = len(blocks)
        self.all = (1 << self.size)-1
        self.quota = self.size << (self.size-1)
        self.f = base.f
        self.tips = {1 << j: base.down[v[0]][0] for j, v in enumerate(blocks)}
        self.above = base.up[span][0]
        self.offset = base.up[span][1]+sum(base.down[v[0]][1] for v in blocks)
        self.lower, self.score = self.price((self.all,)), self.price(tree)
        check(self.lower <= self.score == base.score, "boundary charge")

    def compact(self):
        # Drop columns with a common state and invariant singleton patterns.
        width = self.base.width
        columns = zip(*(format(x, f"0{width}x") for x in (self.above, *self.tips.values())), strict=True)
        keep = [(1,)*(self.size+1)]
        for col in columns:
            x = [int(c, 16) for c in col]
            common = 15
            for v in x:
                common &= v
            if common:
                continue
            if all(v.bit_count() == 1 for v in x) and sum(k > 1 for k in Counter(x).values()) <= 1:
                self.offset += len(set(x))-1
            else:
                keep.append(x)
        self.f = Fitch(keep)
        self.tips = {b: p for b, p in self.f.leaves.items() if b}
        self.above = self.f.leaves[0]
        check((self.price((self.all,)), self.price(self.start)) == (self.lower, self.score), "compression changed bill")
        self.columns = keep[1:]


class Source(Base):
    def candidates(self, n):
        for t in nodes(self.tree):
            if t[0].bit_count() < n:
                continue
            blocks = [t]
            while len(blocks) < n:
                k = max(blocks, key=lambda x: (x[0].bit_count(), x[0]))
                blocks.remove(k)
                blocks.extend(k[1:])
            blocks.sort()
            ids = {k[0]: 1 << j for j, k in enumerate(blocks)}

            def local(a):
                if a[0] in ids:
                    return (ids[a[0]],)
                return pair(local(a[1]), local(a[2]))
            yield Window(self, t[0], blocks, local(t))


def regions(data, only=None):
    with (PUB / "A29-B29/u29-windows.tsv").open() as stream:
        old = list(csv.DictReader(stream, delimiter="\t"))
    with (PUB / "benchmark-founders.tsv").open() as stream:
        founders = {r["case"]: r for r in csv.DictReader(stream, delimiter="\t")}
    with (PUB / "R21-replay.tsv").open() as stream:
        cold = {r["case"]: r for r in csv.DictReader(stream, delimiter="\t") if r["panel"] == "cold"}
    for i in (1, 2, 3, 4, 6, 10):
        c = f"d{i}"
        if only is not None and not only.startswith(c+"-"):
            continue
        f = founders[c]
        folder = data / "larch3-r21.e5SIe8JE/candidate/panels" / ("public" if i == 10 else "validation")
        founder = Source(data / f["source"], int(f["initial_TOTAL"]))
        check(founder.pin == f["source_sha256"], "changed founder")
        solution = Source(folder / "cold" / c / "solution/witness.pb", int(cold[c]["tree"]), founder.identity)
        check(solution.pin == cold[c]["witness_sha256"], "changed R21 solution")
        for start, base in (("founder", founder), ("cold", solution)):
            if only is not None and not only.startswith(f"{c}-{start}-"):
                continue
            forbidden = set()
            for row in old:
                if (row["case"], row["start"]) == (c, start):
                    forbidden.add(sum(int(m, 16) for m in row["blocks"].split(",")))
            check(len(forbidden) == 2, "wrong U29 span register")
            for n in (9, 10):
                r = min(base.candidates(n), key=lambda a: (a.span in forbidden, a.lower, a.span))
                r.fresh = int(r.span not in forbidden)
                forbidden.add(r.span)
                r.name = f"{c}-{start}-{n}"
                # The nine-block choice still excludes a span at ten.
                if only is not None and r.name != only:
                    continue
                r.compact()
                r.case, r.start_kind = c, start
                yield r
