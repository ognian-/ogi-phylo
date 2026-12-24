"""Protocol-locked fresh fixed-exterior problems and synthetic projections."""
from argparse import ArgumentParser
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random

from a13_response_junction import Fitch
from campaign import table
from optimal import check
from u29_region import PUB, Region, encode, nodes, pair, replace, volume
from u30_oracle import decode
from u30_run import rows
from u30_window import Source

A30 = "larch3-A30-B30.H0IyfLus"
LOCK = "dbe4e7082c4364bba0371d5ed471f006b54db0e400dfc128fbdca672be19d7f6"
HEAD = "region panel source n quota offset width above tips start score lower total spans blocks"
SEED = "U31/{}/{}/11"


def shuffle(n, seed):
    rng = Random(seed)
    t = (1,)
    for j in range(1, n):
        a = rng.choice(list(nodes(t)))
        # Insertion replaces the old subtree, whose original mask is
        # smaller than the new branch. Rebuild just the ancestors.
        def visit(z):
            if z == a:
                return pair(z, (1 << j,))
            if not z[0] & a[0]:
                return z
            return pair(visit(z[1]), visit(z[2]))
        t = visit(t)
    return t


def real(data):
    src = data/A30/"unified"
    prior = rows(PUB/"A29-B29/u29-windows.tsv")+rows(src/"walk/inputs.tsv")
    founders = {r["case"]: r for r in rows(PUB/"benchmark-founders.tsv")}
    cold = {r["case"]: r for r in rows(PUB/"R21-replay.tsv") if r["panel"] == "cold"}
    for i in (1, 2, 3, 4, 6, 10):
        c = f"d{i}"
        f = founders[c]
        base = Source(data/f["source"], int(f["initial_TOTAL"]))
        check(base.pin == f["source_sha256"], "changed founder")
        folder = data/"larch3-r21.e5SIe8JE/candidate/panels"/("public" if i == 10 else "validation")
        witness = Source(folder/"cold"/c/"solution/witness.pb", int(cold[c]["tree"]), base.identity)
        check(witness.pin == cold[c]["witness_sha256"], "changed cold solution")
        for kind, b in (("founder", base), ("cold", witness)):
            used = {sum(int(m, 16) for m in r["blocks"].split(",")) for r in prior
                    if r["case"] == c and r["start"] == kind}
            check(len(used) == 4, "span history changed")
            r = min(b.candidates(11), key=lambda w: (w.span in used, w.lower, w.span))
            r.name, r.panel, r.case = f"{c}-{kind}", "natural", c
            r.fresh = r.span not in used
            r.compact()
            check(r.full(r.start) == r.score, "bad original tree")
            yield r
            z = copy(r)
            z.name, z.panel = r.name+"-shuffled", "shuffled"
            z.start = shuffle(r.size, SEED.format(c, kind))
            z.score = z.price(z.start)
            check(z.full(z.start) == z.score, "bad shuffled start")
            yield z


class Local(Region):
    """Just the observable boundary. The algorithm cannot inspect a solved tree."""

    def __init__(self, row):
        self.name, self.panel = row["region"], row["panel"]
        self.size = n = int(row["n"])
        self.quota, self.all = n << (n-1), (1 << n)-1
        self.offset = int(row["offset"])
        self.start = decode(row["start"], self.all)
        self.above = int(row["above"], 16)
        self.tips = {1 << j: int(v, 16) for j, v in enumerate(row["tips"].split(","))}
        self.width = int(row["width"])
        self.f = Fitch([[1]]*self.width)
        self.score = self.price(self.start)
        self.lower = self.price((self.all,))
        check(self.size == len(self.tips) and self.lower <= self.score and self.width >= 1,
              "bad boundary")


def record(r, pin, span="-", blocks="-"):
    width = len(r.columns)+1 if hasattr(r, "columns") else r.width
    return (r.name, r.panel, pin, r.size, r.quota, r.offset, width, format(r.above, "x"),
            ",".join(format(x, "x") for x in r.tips.values()), encode(r.start), r.score,
            r.lower, volume((r.all,)), span, blocks)


def inputs(data, synthetic=None):
    if synthetic is None:
        for r in real(data):
            yield record(r, r.base.pin, format(r.span, "x"), ",".join(format(x[0], "x") for x in r.blocks))
        return
    for z in rows(synthetic):
        # Exclude every evaluation field from both boundary and identity.
        names = ("case", "split", "n", "sites", "ua", "tips", "start")
        name, panel, n, sites, ua, tips, tree = [z[k] for k in names]
        letter = dict(zip("ACGT", "1248"))
        def bits(s):
            check(len(s) == int(sites), "malformed observation")
            return "".join(letter[x] for x in s)
        r = Local(dict(region=name, panel=panel, n=n, width=sites, above=bits(ua),
                       tips=",".join(map(bits, tips.split(","))), start=tree, offset=0))
        yield record(r, sha256("\t".join(z[k] for k in names).encode()).hexdigest())


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("dest", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("--synthetic", type=Path)
    a = p.parse_args()
    check(sha256((a.dest.parent/"registered.txt").read_bytes()).hexdigest() == LOCK, "protocol drift")
    a.dest.mkdir()
    table(a.dest/"inputs.tsv", HEAD, inputs(a.data, a.synthetic))
