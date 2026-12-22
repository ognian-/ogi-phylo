"""Acquire independent score-preserving NNI walks. Publish only the prefix here."""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from random import Random

from a13_response_junction import Fitch
from a15_founder import Experiment, Node, check, nni, parse, proper, table, tags
from a15_temporal import rows
from independent import replay

PANELS = ("d2", "d5", "d6", "d10", "early", "terminal")
CLOCK = 6
HORIZONS = (1, 4, 12)
HEADER = "panel group donor step score probes cut graft key clades"


class Alignment(Experiment):
    """Reuse the persistent Fitch tree with arbitrary ranks and pinned source."""
    def __init__(self, source, panel):
        name = panel if panel.startswith("d") else "d10"
        cohort = "public" if name == "d10" else "validation"
        self.path = (source/"larch3-r21.e5SIe8JE/candidate/panels"/cohort/"cold"/name/
                     "solution/witness.pb")
        g = replay.native(self.path)
        obs, self.children, ua, self.floor, _ = replay.parse_tree(g, literal=True)
        self.root, = self.children[ua]
        self.ranks = {name: j for j, name in enumerate(sorted(obs))}
        self.n = n = len(obs)
        self.full = (1 << n)-1
        self.work = Counter()
        self.graph = g
        self.columns = [bytearray([1 << b"ACGT".index(base)]) * (n+1)
                        for base in g.reference.upper()]
        for i, leaf in enumerate(sorted(obs), 1):
            for site, mask in obs[leaf]:
                self.columns[site-1][i] = mask
        # A site constant across all named tips and reference has no effect on
        # transitions or on equality of response rows. Verify on all sites later.
        check(all(set(c) <= {1, 2, 4, 8} for c in self.columns), "nonliteral observations")
        varying = [c for c in self.columns if len(set(c)) > 1]
        self.fitch = Fitch(varying)
        self.tips = {m: Node(m, r, 0, sha256(m.to_bytes(40, "little")).digest())
                     for m, r in self.fitch.leaves.items() if m}

    def resolve(self, seed):
        """Random binary resolution of the original witness, with a price check."""
        gen = Random(seed)

        def visit(v):
            if not self.children[v]:
                return self.tips[1 << self.ranks[self.graph.names[v]]]
            pool = [visit(x) for x in self.children[v]]
            while len(pool) > 1:
                a = pool.pop(gen.randrange(len(pool)))
                b = pool.pop(gen.randrange(len(pool)))
                pool.append(self.join(a, b))
            return pool[0]

        tree = visit(self.root)
        check(self.score(tree) == self.floor, "refinement changed starting price")
        return tree


def starts(source, e, panel):
    if panel.startswith("d"):
        return [e.resolve(f"T18:{panel}:{35101+i}") for i in range(36)]
    result = []
    histories = source/"larch3-A17-B17.qrfvZtIE"
    for path in (histories/"founder", histories/"memory"):
        tracks = defaultdict(list)
        for r in rows(path/"parent-history.tsv"):
            if r["phase"] == "tbr":
                tracks[r["lineage"]].append(r)
        check(len(tracks) == 18, "wrong T17 cohort")
        for _, seq in sorted(tracks.items()):
            # Last record repeats the stopping tree.
            row = seq[-8 if panel == "early" else -1]
            tree = e.read(parse(row["clades"]))
            check(tree.key.hex() == row["key"] and e.score(tree) == int(row["score"]),
                  "changed observation or input ranks")
            result.append(tree)
    return result


def line(panel, group, donor, step, price, probes, action, tree):
    return [panel, group, donor, step, price, probes, *map(hex, action),
            tree.key.hex(), tags(proper(tree))]


def walk(e, panel, group, donor, tree, previous, first, last):
    price = e.score(tree)
    for step in range(first, last+1):
        choices = list(nni(tree))
        check(len(choices) == 2*(e.n-2), "orientation count")
        Random(f"T18-{panel}-{35101+6*group+donor}-{step}").shuffle(choices)
        for probes, (act, _, _) in enumerate(choices, 1):
            moved = e.move(tree, act)
            if moved.key not in previous and e.score(moved) == price:
                break
        else:
            raise ValueError(f"No unvisited neutral neighbor for {panel} {group} {donor} {step}")
        tree = moved
        previous.add(tree.key)
        yield line(panel, group, donor, step, price, probes, act, tree)


def acquire(source, out):
    out.mkdir()
    data, inputs = [], []
    for panel in PANELS:
        e = Alignment(source, panel)
        initial = starts(source, e, panel)
        inputs.append((panel, sha256(e.path.read_bytes()).hexdigest(), e.n, len(e.columns),
                       e.floor, len({x.key for x in initial})))
        for i, tree in enumerate(initial):
            group, donor = divmod(i, 6)
            data.append(line(panel, group, donor, 0, e.score(tree), 0, (0, 0), tree))
            data.extend(walk(e, panel, group, donor, tree, {tree.key}, 1, CLOCK))
        print(panel, inputs[-1][2:], e.work["probe"], flush=True)
    table(out/"inputs.tsv", "panel sha256 tips sites reference_score distinct", inputs)
    table(out/"prefix.tsv", HEADER, data)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    a = cli.parse_args()
    acquire(a.source, a.out)
