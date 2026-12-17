"""Fresh grammar admissions under exact shared physical derivation pricing."""

import argparse
import json
import sys
import time
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations, product
from pathlib import Path
from random import Random

import numpy as np

import frontier_trials as ft
from active_temporal_profiles import Frontier, extras
from construct_spectral_graph import Landscape
from frontier_actions import digest, require, table
from memory_temporal_physical import Blocks, Chart, native, rights
from next_paid_quartet import binary
from phase_tie_repair import rooted, snapshot
from survive_predict import read_rows

sys.path.insert(0, str(ft.TESTS))
from repl import encode_source

SEED = 7719320
ARMS = (
    "greedy",
    "diversity",
    "compensation",
    "minimax",
    "random0",
    "random1",
    "random2",
    "random3",
)


def signatures(x):
    """Price all named founder topologies and decode their literal root genomes."""
    r = x["reference"]
    leaves = {
        t: np.array([a != b for a, b in zip(v, r, strict=True)])
        for t, v in x["leaves"].items()
    }

    def pair(a, b):
        return ~a & ~b, a & b, (a != b).astype(np.int16)

    def triplet(a, b, c):
        lo, hi, cost = pair(a, b)
        return ~hi & ~c, ~lo & c, cost + ((lo & c) | (hi & ~c))

    base = np.zeros((3, 512, len(r)), dtype=np.int16)
    for i, group in enumerate(x["groups"]):
        a, b, c = [leaves[t] for t in group]
        vals = np.array([triplet(a, b, c), triplet(a, c, b)], dtype=np.int16)
        base += vals[(np.arange(512) >> i) & 1].transpose(1, 0, 2)
    for j, anchor in enumerate(x["anchors"]):
        for a, b in anchor:
            base[:, j * 256 : (j + 1) * 256] += np.array(
                pair(leaves[a], leaves[b]), dtype=np.int16
            )[:, None, :]
    lo, hi, cost = base
    roots = [(id // 256, np.packbits(z).tobytes()) for id, z in enumerate(hi > lo + 1)]
    sites = cost + np.minimum(hi, lo + 1)
    patterns = defaultdict(list)
    for i in range(len(r)):
        patterns[tuple(seq[i] for seq in leaves.values())].append(i)
    cols = np.array(
        [idx[0] for idx in sorted(patterns.values(), key=lambda z: -len(z))[:18]]
    ).reshape(-1, 3)
    return roots, sites, cols


def assign(x, t):
    # Assignment matches independent assign_tree with the parent preferred on ties.
    bases = np.array(list(b"ACGT"), dtype=np.uint8)

    def decode(s):
        return (np.frombuffer(s.encode(), dtype=np.uint8)[:, None] == bases).argmax(
            axis=1
        )

    ref = decode(x["reference"])
    rows = {}

    def cost(u):
        if isinstance(u, str):
            y = (decode(x["leaves"][u])[:, None] != np.arange(4)[None, :]).astype(
                np.int32
            ) * 1000
        else:
            y = sum(cost(c) for c in u)
        rows[u] = y
        return np.minimum(y, y.min(axis=1)[:, None] + 1)

    result = int(cost(t)[np.arange(len(ref)), ref].sum())
    states = {}

    def visit(u, parent):
        y = rows[u]
        z = np.where(
            y[np.arange(len(ref)), parent] <= y.min(axis=1) + 1,
            parent,
            y.argmin(axis=1),
        )
        states[u] = z.tolist()
        if not isinstance(u, str):
            for c in u:
                visit(c, z)

    visit(t, ref)
    return states, result


def menu(x, price, case):
    roots, sites, _cols = signatures(x)
    costs = sites.sum(axis=1)
    require(costs[0] == price, "founder pricing")
    graph = Landscape(x)
    strict = np.flatnonzero(costs < price)
    neutral = [int(i) for i in np.flatnonzero(costs == price) if i]
    neutral.sort(key=lambda i: (-i.bit_count(), i))
    a = neutral[0] if neutral else 0
    b = max(
        neutral or [0], key=lambda j: (int(roots[j] != roots[a]), (a ^ j).bit_count())
    )
    starts = [a, b]
    if len(strict):
        optimum = int(np.argmin(costs))
        starts.append(optimum)
        starts.append(
            max(map(int, strict), key=lambda j: ((j ^ optimum).bit_count(), -costs[j]))
        )
    trees = [ft.tree(x, *divmod(i, 256)) for i in starts]
    # One direct resolution, a top-scoring assignment, and its complement.
    modes = [0, int(np.argmin(costs)), int(np.argmin(costs)) ^ 255, 85, 170, 255]
    for code in modes:
        star = ft.tree(x, *divmod(code, 256))
        t = binary(star, graph.calc)
        if t is None:
            current = list(star)
            while len(current) > 1:
                current.append((current.pop(0), current.pop(0)))
            t = current[0]
        if graph.score(t) < price and t not in trees:
            trees.append(t)
    return trees


class Supports(Frontier):
    def __init__(self, x, h):
        super().__init__(x, h)
        self.groups = {sum(h.tips[v] for v in group) for group in x["groups"]}
        self.history = {}

    def tags(self, chart, node):
        if isinstance(node, int):
            return [frozenset()]
        if chart.previous is not None and node not in chart.changed:
            return self.tags(chart.previous, node)
        key = chart, node
        if key in self.history:
            return self.history[key]
        options = []
        for group in chart.slots[node].values():
            options.append([value for u in group for value in self.tags(chart, u)])
        mark = (
            frozenset((node,))
            if node is not None and sum(node[1]) in self.groups
            else frozenset()
        )
        rows = [mark.union(*choice) for choice in product(*options)]
        self.history[key] = rows
        return rows

    def priced(self, chart):
        val = self.evaluate(chart)
        totals = np.stack(self.visit(chart, None)).sum(axis=1)
        contexts = {}
        for tags, cost in zip(self.tags(chart, None), totals, strict=True):
            require(len(tags) == 8, "coherent context")
            for key in tags:
                contexts[key] = min(int(cost), contexts.get(key, 10**9))
        return val, contexts


def emit(case, parent, z, stage, s):
    return {
        "case": case,
        "parent": parent,
        "stage": stage,
        "count": z.derivations,
        "physical_nodes": len(z.slots),
        "edges": len(z.edges),
        "recomputed": z.evals,
        **{
            k: ",".join(map(str, v)) if isinstance(v, np.ndarray) else v
            for k, v in s.items()
        },
    }


def worker(job):
    row, root, check = job
    start = time.process_time_ns()
    case = row["case"]
    price = int(row["admission"])
    x = ft.data(f"literal-{SEED}/{case}")
    src = Path(row["snapshot"]) / "source.pb"
    original, basis, total = snapshot(src)
    require(total == price and original == rooted(ft.tree(x, 0, 0)), "different source")
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Supports(x, h)
    init, _baseline = scorer.priced(first)
    require(init["best"] == price and first.derivations == 1, "singleton")
    shapes = menu(x, price, case)
    folder = root / "files" / case
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    literal = []
    for i, tree in enumerate(shapes):
        states, cost = assign(x, tree)
        path = folder / f"{i}.pb"
        if not check:
            encode_source(path, x["reference"].encode(), [(tree, states)])
        require(
            snapshot(path) == (rooted(tree), basis, cost) and cost <= price,
            "price or observations",
        )
        literal.append((cost, rights(native(path), h.tips), path, digest(path)))
    built = time.process_time_ns()
    arms = sorted(range(len(shapes)), key=lambda i: (literal[i][0], i))
    greedy = tuple(sorted(arms[:2]))
    require(literal[arms[1]][0] < price, "missing strict")
    initial = {}
    data = {}
    for i, j in combinations(range(len(shapes)), 2):
        if i not in initial:
            a = Chart(h, literal[i][1], first)
            initial[i] = (a, scorer.priced(a)[0])
        a, v = initial[i]
        end = Chart(h, literal[j][1], a)
        w, c = scorer.priced(end)
        data[i, j] = ((first, a, end), (init, v, w), c)
        require(w["best"] <= min(literal[i][0], literal[j][0]), "lost donor")
    keys = sorted(set().union(*(set(d[2]) for d in data.values())))
    target = [min(c.get(k, price + 1) for _, _, c in data.values()) for k in keys]
    candidates = []
    criteria = {}
    for pair, (chain, measures, c) in data.items():
        w = measures[-1]
        z = chain[-1]
        gap = [c.get(k, price + 1) - low for k, low in zip(keys, target, strict=True)]
        comp = int(w["best"] + (w["block"] + w["deficit"]).sum())
        i, j = pair
        criteria[pair] = (max(gap), sum(gap), w["best"], comp)
        candidates.append(
            {
                "case": case,
                "i": i,
                "j": j,
                "first": literal[i][0],
                "second": literal[j][0],
                "best": w["best"],
                "cost": comp,
                "worst": max(gap),
                "sum": sum(gap),
                "count": z.derivations,
                "edges": len(z.edges),
                "covered": len(c),
                "contexts": ",".join(str(c.get(v, "")) for v in keys),
            }
        )
    diversity = max(
        (pair for pair, d in data.items() if d[1][-1]["best"] == price),
        key=lambda pair: (len(data[pair][2]), len(data[pair][0][-1].edges)),
    )
    compensation = min(data, key=lambda p: (criteria[p][3], criteria[p][2], p))
    minimax = min(data, key=lambda p: (criteria[p][:3], p))
    randoms = Random(f"foundry/{SEED}/{case}").sample(list(data), 4)
    rows = []
    features = []
    stages = []
    for index, (method, pair) in enumerate(
        zip(ARMS, [greedy, diversity, compensation, minimax, *randoms], strict=True)
    ):
        parent = f"p{index:03d}"
        chain, measures, c = data[pair]
        i, j = pair
        row0 = {"case": case, "parent": parent}
        rows.append(
            {
                **row0,
                "method": method,
                "before": price,
                "price": min(literal[i][0], literal[j][0]),
                "i": i,
                "j": j,
                "admission": measures[2]["best"],
                "neutral": str(literal[i][2]),
                "child": str(literal[j][2]),
                "neutral_sha": literal[i][3],
                "child_sha": literal[j][3],
            }
        )
        features.append(
            {
                **row0,
                **extras(chain, measures),
                "first_literal": literal[i][0],
                "second_literal": literal[j][0],
                "worst": criteria[pair][0],
                "sum_regret": criteria[pair][1],
                "support": len(c),
            }
        )
        for stage, (z, s) in enumerate(zip(chain, measures, strict=True)):
            stages.append(emit(case, parent, z, stage, s))
    contexts = [
        {
            "case": case,
            "id": i,
            "slot": sum(k[1]),
            "partition": ",".join(map(str, k[1])),
            "genome": k[0].decode(),
            "floor": target[i],
        }
        for i, k in enumerate(keys)
    ]
    stats = {
        "case": case,
        "donors": len(shapes),
        "pairs": len(data),
        "derivations": sum(z[-1].derivations for z, _, _ in data.values()),
        "messages": scorer.evals,
        "build_ns": built - start,
        "process_ns": time.process_time_ns() - start,
    }
    print(case, stats["pairs"], stats["process_ns"] / 1e9, flush=True)
    return rows, features, stages, candidates, contexts, [stats]


def run(archive, check, jobs):
    roster = archive / "panel/roster.tsv"
    root = archive / "policy"
    rows = read_rows(roster)
    require(len(rows) == 64 and all(r["seed"] == str(SEED) for r in rows), "cohort")
    with ProcessPoolExecutor(jobs) as pool:
        results = list(pool.map(worker, [(r, root, check) for r in rows]))
    files = [root / "plan.json", roster, Path(__file__).resolve()]
    for idx, name in enumerate(
        ("offers", "features", "stages", "candidates", "contexts", "cost")
    ):
        file = root / (name + ".tsv")
        flat = [item for record in results for item in record[idx]]
        if name != "cost" or not check:
            table(file, flat, check=check or file.exists())
        files.append(file)
    files += sorted(root.glob("files/*/*.pb"))
    content = (
        json.dumps({str(p): digest(p) for p in files}, indent=2, sort_keys=True) + "\n"
    )
    lock = root / "lock.json"
    if not check and not lock.exists():
        lock.write_text(content)
    require(lock.read_text() == content, "lock drift")
    print("sealed", digest(lock), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--jobs", type=int, default=2)
    args = cli.parse_args()
    run(args.archive.resolve(), args.check, args.jobs)
