"""Price every physical-DAG site pair and triple with matched topology witnesses."""

import argparse
import ctypes
from collections import Counter
from itertools import combinations
from math import comb
from pathlib import Path
from time import perf_counter

import numpy as np

from directed_oracle import native
from frontier_actions import digest, read, require, table
from reach_policy_language import grammar
from reach_policy_sites import observations, sankoff
from survive_predict import read_rows

HERE = Path(__file__).resolve().parent
REACH = "atg-reach.AOhb4FEy"


def upper(graph, ref, leaves):
    """Fixed parent states give a computable upper bound for EVERY derivation.

    At each slot allow an adversary to pick the worst alternative after the
    parent state has been chosen. Reassignment on a fixed topology can only
    reduce cost. Equality to the independent optimum certifies invariance.
    """
    g = grammar(graph)
    bases = np.array([1, 2, 4, 8], dtype=np.uint8)[:, None]
    columns = np.flatnonzero(
        np.logical_or.reduce([ref != leaf for leaf in leaves.values()])
    )
    out = np.zeros(len(ref), dtype=np.int32)
    for start in range(0, len(columns), 1024):
        col = columns[start : start + 1024]
        messages = {}
        for v, slots in g.slots.items():
            if not slots:
                messages[v] = (bases != leaves[graph.names[v]][col]).astype(np.uint16)
                continue
            cost = np.zeros((4, len(col)), dtype=np.uint16)
            for alternatives in slots.values():
                kids = iter(alternatives)
                worst = messages[next(kids)]
                for child in kids:
                    worst = np.maximum(worst, messages[child])
                cost += worst
            if v == g.root:
                out[col] = cost[(bases == ref[col]).argmax(axis=0), np.arange(len(col))]
            else:
                messages[v] = np.minimum(cost, cost.min(axis=0) + 1)
    return out


class Oracle:
    def __init__(self, lib, graph, ref, leaves, active):
        self.lib = ctypes.CDLL(str(lib))
        price = self.lib.block_price
        ptr = np.ctypeslib.ndpointer
        i32 = ptr(dtype=np.int32, ndim=1, flags="C_CONTIGUOUS")
        price.argtypes = [
            ctypes.c_int,
            ctypes.c_int,
            i32,
            i32,
            i32,
            i32,
            ptr(dtype=np.uint8, ndim=2, flags="C_CONTIGUOUS"),
            ctypes.c_int,
            i32,
            i32,
            ptr(dtype=np.uint16, ndim=1, flags="C_CONTIGUOUS"),
        ]
        price.restype = ctypes.c_int
        self.price = price
        self.active = active
        g = grammar(graph)
        require(
            tuple(sorted(leaves)) == g.tips
            and len(leaves) < 65534
            and len(active) > 0
            and graph.reference.upper()
            == bytes(b"ACGT"[int(x).bit_length() - 1] for x in ref),
            "different basis",
        )
        ids = {v: i for i, v in enumerate(g.slots)}
        ranks = {name: i + 1 for i, name in enumerate(g.tips)}
        self.n = len(ids)
        require(ids[g.root] == self.n - 1, "root not last")
        node, slot, child, tip = [0], [0], [], []
        for v, parts in g.slots.items():
            tip.append(-1 if parts else ranks[graph.names[v]])
            for alternatives in parts.values():
                arc = sorted(ids[c] for c in alternatives)
                require(arc and arc[-1] < ids[v], "cycle or empty slot")
                child.extend(arc)
                slot.append(len(child))
            node.append(len(slot) - 1)
        self.node, self.slot, self.child, self.tip = [
            np.array(x, dtype=np.int32) for x in (node, slot, child, tip)
        ]
        states = np.vstack([ref[active], *(leaves[name][active] for name in g.tips)])
        decode = np.array([-1, 0, 1, -1, 2, -1, -1, -1, 3], dtype=np.int8)[states]
        require((decode >= 0).all(), "nonconcrete site")
        self.obs = np.ascontiguousarray(decode, dtype=np.uint8)

    def solve(self, block):
        m = len(self.active)
        require(
            1 <= len(block) <= 5 and min(block) >= 0 and max(block) < m, "invalid block"
        )
        cols = np.array(block, dtype=np.int32)
        selected = np.empty(len(self.slot) - 1, dtype=np.int32)
        values = np.empty(m, dtype=np.uint16)
        score = self.price(
            self.n,
            m,
            self.node,
            self.slot,
            self.child,
            self.tip,
            self.obs,
            len(cols),
            cols,
            selected,
            values,
        )
        require(score >= 0 and int(values[cols].sum()) == score, "failed block oracle")
        return score, values.astype(np.int32), selected


def prepare(root, case):
    archive = root.parent / REACH / "policy/dag/main"
    rows = [r for r in read_rows(archive / "sites.tsv") if r["case"] == case]
    controls = {r["arm"]: r for r in rows}
    graphs = {}
    for arm in ("base", "release"):
        run = archive / "runs" / case / arm / "run"
        state = read(run / "RESULT.json")["grammar"]
        source = run / state["snapshot"] / "source.pb"
        require(
            state["source_sha256"] == digest(source) == controls[arm]["source_sha"],
            "unbound owner",
        )
        graphs[arm] = native(source)
        if arm == "base":
            witness = native(run / "grammar-000000/witness.pb")
    ref, leaves, score = observations(witness)
    literal = sankoff(witness, ref, leaves)
    require(int(literal.sum()) == score, "witness cost")
    minima = [sankoff(g, ref, leaves) for g in graphs.values()]
    lo = minima[0]
    require(
        np.array_equal(lo, minima[1])
        and int(lo.sum()) == int(controls["base"]["independent"]),
        "singleton intervention",
    )
    high = np.maximum.reduce([upper(g, ref, leaves) for g in graphs.values()])
    require(
        np.all(lo <= literal) and np.all(literal <= high), "invalid singleton interval"
    )
    active = np.flatnonzero(high > lo)
    return ref, leaves, graphs, active, lo, high, literal


class Cover:
    """Every stored vector is realized on one physical derivation of this owner."""

    def __init__(self, oracle, lo):
        self.oracle = oracle
        self.lo = lo
        self.costs = []
        self.trees = []
        self.calls = []
        self.keys = {}
        self.zeros = [0] * len(lo)
        self.bands = [{} for _ in lo]

    def solve(self, block):
        score, values, selected = self.oracle.solve(block)
        excess = values - self.lo
        require(np.all(excess >= 0), "impossible witness")
        key = excess.tobytes()
        if key not in self.keys:
            index = len(self.keys)
            self.keys[key] = index
            self.costs.append(excess)
            self.trees.append(selected)
            bit = 1 << index
            for i, c in enumerate(excess.tolist()):
                self.bands[i][c] = self.bands[i].get(c, 0) | bit
                if c == 0:
                    self.zeros[i] |= bit
        delta = score - sum(int(self.lo[k]) for k in block)
        self.calls.append((*block, *([-1] * (3 - len(block))), delta, self.keys[key]))
        return delta

    def singles(self):
        for i in range(len(self.lo)):
            if not self.zeros[i]:
                require(self.solve((i,)) == 0, "wrong marginal")

    def pairs(self):
        n = len(self.lo)
        pair = np.zeros((n, n), dtype=np.int32)
        for i, j in combinations(range(n), 2):
            if not self.zeros[i] & self.zeros[j]:
                pair[i, j] = pair[j, i] = self.solve((i, j))
        return pair

    def holds(self, i, j, k, b):
        for a in range(b + 1):
            x = self.bands[i].get(a, 0)
            if x:
                for c in range(b - a + 1):
                    if x & self.bands[j].get(c, 0) & self.bands[k].get(b - a - c, 0):
                        return True
        return False

    def triples(self, pair):
        n = len(pair)
        penalties = pair.tolist()
        out = np.zeros(comb(n, 3), dtype=np.uint16)
        cursor = 0
        z = self.zeros
        for i in range(n - 2):
            row = penalties[i]
            for j in range(i + 1, n - 1):
                second = penalties[j]
                for k in range(j + 1, n):
                    if not (z[i] & z[j] & z[k]):
                        x, y, t = row[j], row[k], second[k]
                        lb = max(x, y, t, (x + y + t + 1) // 2)
                        if not lb or not self.holds(i, j, k, lb):
                            actual = self.solve((i, j, k))
                            require(lb <= actual < 65536, "triple lower bound")
                            lb = actual
                        out[cursor] = lb
                    cursor += 1
            if i % 50 == 0:
                print("triples", i, cursor, len(self.costs), flush=True)
        require(cursor == len(out), "missing triple")
        return out


def save(path, data, check):
    if not check and not path.exists():
        np.savez_compressed(path, **data)
    with np.load(path, allow_pickle=False) as old:
        require(
            set(old.files) == set(data)
            and all(np.array_equal(old[k], v) for k, v in data.items()),
            ("changed costs", path),
        )


def run(root, case, check):
    folder = root / "shared" / case
    folder.mkdir(exist_ok=True, parents=True)
    lib = root / "shared/block.so"
    start = perf_counter()
    ref, leaves, graphs, active, lo, hi, literal = prepare(root, case)
    print(case, "active", len(active), "gaps", int((literal > lo).sum()), flush=True)
    save(
        folder / "sites.npz",
        {"active": active, "lo": lo, "hi": hi, "literal": literal},
        check,
    )
    rows = []
    for arm, g in graphs.items():
        oracle = Oracle(lib, g, ref, leaves, active)
        cover = Cover(oracle, lo[active])
        cover.singles()
        first = len(cover.calls)
        pair = cover.pairs()
        pairs = len(cover.calls) - first
        print(
            case,
            arm,
            "pairs",
            first,
            pairs,
            len(cover.costs),
            Counter(pair.ravel().tolist()),
            flush=True,
        )
        triples = cover.triples(pair)
        print(
            case,
            arm,
            "triples",
            len(cover.calls),
            len(cover.costs),
            Counter(triples.tolist()),
            flush=True,
        )
        path = folder / (arm + ".npz")
        save(
            path,
            {
                "pair": pair,
                "triples": triples,
                "calls": np.array(cover.calls, dtype=np.int32),
                "regrets": np.stack(cover.costs),
                "selected": np.stack(cover.trees),
            },
            check,
        )
        rows.append(
            {
                "case": case,
                "arm": arm,
                "positions": len(ref),
                "active": len(active),
                "single_calls": first,
                "pair_calls": pairs,
                "triple_calls": len(cover.calls) - first - pairs,
                "witnesses": len(cover.costs),
                "pairs_positive": np.count_nonzero(pair) // 2,
                "triples_positive": np.count_nonzero(triples),
            }
        )
    file = folder / "summary.tsv"
    table(file, rows, check=check or file.exists())
    print(case, "elapsed", perf_counter() - start, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("d1", "d2", "d3", "d4", "d5", "d6", "d8", "d10"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.check)
