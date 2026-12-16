"""Physical admission profiles with exact whole-alignment compensation."""

import argparse
import time
from collections import Counter
from itertools import product
from math import log2
from pathlib import Path

import frontier_trials as ft
import numpy as np
from directed_oracle import native
from frontier_actions import digest, require, table
from memory_temporal_physical import Chart, rights
from memory_temporal_profiles import Blocks, profiles
from memory_temporal_variants import BLOCK
from survive_predict import read_rows

OLD = "atg-memory.Vqv2L2c4"


class Frontier:
    """One biallelic per-column message per physical derivation, with free internals."""

    def __init__(self, x, h):
        ref = x["reference"]
        idx = {}
        for i in range(len(ref)):
            bits = tuple(seq[i] != ref[i] for seq in x["leaves"].values())
            idx.setdefault(bits, []).append(i)
        require(len(idx) >= 18, "not enough patterns for six triples")
        common = Counter({bits: len(items) for bits, items in idx.items()})
        self.blocks = np.array([idx[a][0] for a, _ in common.most_common(18)]).reshape(
            -1, 3
        )
        self.tips = {}
        for label, s in x["leaves"].items():
            hit = np.array(
                [a != b for a, b in zip(s, ref, strict=True)], dtype=np.int32
            )
            self.tips[h.tips[label]] = [np.stack([hit, 1 - hit], axis=1)]
        self.cache = {}
        self.evals = 0

    def visit(self, chart, node):
        if isinstance(node, int):
            return self.tips[node]
        if chart.previous is not None and node not in chart.changed:
            return self.visit(chart.previous, node)
        key = chart, node
        if key in self.cache:
            return self.cache[key]
        options = []
        for group in chart.slots[node].values():
            options.append([value for u in group for value in self.visit(chart, u)])
        out = []
        for choice in product(*options):
            conditional = sum(choice)
            if node is None:
                out.append(conditional[:, 0])
            else:
                out.append(np.minimum(conditional, conditional[:, ::-1] + 1))
        self.evals += 1
        self.cache[key] = out
        return out

    def evaluate(self, chart):
        require(chart.derivations <= 10000, "bounded discovery panel only")
        vals = np.stack(self.visit(chart, None))
        require(len(vals) == chart.derivations, "physical incidence")
        block = vals[:, self.blocks].sum(2)
        require(
            np.array_equal(block.min(0), chart.joint)
            and np.array_equal(vals.min(0)[self.blocks].sum(1), chart.single),
            "block pricing",
        )
        return summary(vals.sum(1), block)


def summary(cost, block):
    floor = cost.min()
    b = block.min(0)
    gap = np.where(block == b, cost[:, None], np.inf).min(0).astype(int) - floor
    viable = block[cost == floor].min(0) - b
    one = block[cost <= floor + 1].min(0) - b
    require(np.array_equal(gap == 0, viable == 0), "conditional prices")
    return {
        "best": int(floor),
        "block": b,
        "penalty": gap,
        "deficit": viable,
        "near": one,
        "whole_ties": int((cost == floor).sum()),
    }


def extras(chain, measures):
    a, b, c = chain
    initial, neutral, end = measures
    return {
        "rights_neutral": len(b.edges) - len(a.edges),
        "rights_child": len(c.edges) - len(b.edges),
        "joint_neutral": int((a.joint - b.joint).sum()),
        "joint_child": int((b.joint - c.joint).sum()),
        "single_neutral": int((a.single - b.single).sum()),
        "single_child": int((b.single - c.single).sum()),
        "changed_blocks": int((c.joint < a.joint).sum()),
        "largest_change": int((a.joint - c.joint).max()),
        "gap_change": int(np.abs((a.joint - a.single) - (c.joint - c.single)).sum()),
        **{f"gap{i}": int((z.joint - z.single).sum()) for i, z in enumerate(chain)},
        "log_growth_neutral": log2(b.derivations) - log2(a.derivations),
        "log_growth_child": log2(c.derivations) - log2(b.derivations),
        "price_at_admission": end["best"],
        "penalty_initial": int(initial["penalty"].sum()),
        "penalty_neutral": int(neutral["penalty"].sum()),
        "penalty_end": int(end["penalty"].sum()),
        "penalty_max": int(end["penalty"].max()),
        "deficit_initial": int(initial["deficit"].sum()),
        "deficit_end": int(end["deficit"].sum()),
        "near_end": int(end["near"].sum()),
        "whole_ties": end["whole_ties"],
        "recoverable": int(((a.joint > c.joint) & (end["penalty"] == 0)).sum()),
        "improved_but_costly": int(((a.joint > c.joint) & (end["penalty"] > 0)).sum()),
    }


def generate(root, seed, selected, features):
    source = {
        r["case"]: Path(r["snapshot"]) / "source.pb"
        for r in read_rows(root / "policy/roster.tsv")
    }
    parents = {
        (r["case"], r["parent"]): r
        for r in read_rows(root / "temporal/fresh/parents.tsv")
    }
    ix = {(r["case"], r["parent"]): r for r in features}
    last = None
    rows = []
    stages = []
    for case, parent in sorted(selected):
        if last != case:
            x = ft.data(f"literal-{seed}/{case}")
            h = Blocks(x, source[case])
            original = Chart(h, rights(native(source[case]), h.tips))
            scorer = Frontier(x, h)
            last = case
        chain = [original]
        p = parents[case, parent]
        for tag in ("neutral", "child"):
            path = Path(p[tag])
            require(digest(path) == p[tag + "_sha"], "proposal")
            chain.append(Chart(h, rights(native(path), h.tips), chain[-1]))
        measures = [scorer.evaluate(z) for z in chain]
        for i, (z, stats) in enumerate(zip(chain, measures, strict=True)):
            stages.append(
                {
                    "case": case,
                    "parent": parent,
                    "stage": i,
                    "count": z.derivations,
                    "physical_nodes": len(z.slots),
                    "edges": len(z.edges),
                    "recomputed": z.evals,
                    **{
                        k: ",".join(map(str, v)) if isinstance(v, np.ndarray) else v
                        for k, v in stats.items()
                    },
                }
            )
        r = {k: v for k, v in ix[case, parent].items() if k not in BLOCK}
        require(
            measures[0]["best"] == int(p["before"])
            and measures[-1]["best"] <= int(p["price"]),
            "counterfactual",
        )
        rows.append({**r, **extras(chain, measures)})
    return rows, stages


def main(u, fresh, check):
    tic = time.process_time()
    root = u if fresh else u.parent / OLD
    if fresh:
        selected = {
            (r["case"], r["parent"])
            for r in read_rows(u / "panel/sample.tsv")
            if r["parent"].startswith("p")
        }
        features = list(profiles(root, root / "temporal/fresh", 7719319))
    else:
        selected = {
            (r["case"], r["parent"])
            for r in read_rows(root / "panel/history.tsv")
            if r["neutral_sha"]
        }
        features = read_rows(root / "temporal/features.tsv")
    rows, stages = generate(root, 7719318 + fresh, selected, features)
    folder = u / "temporal"
    key = "fresh" if fresh else "prior"
    table(folder / (key + "-stages.tsv"), stages, check)
    table(folder / (key + "-features.tsv"), rows, check)
    print(key, len(rows), len(stages), time.process_time() - tic)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--fresh", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.u.resolve(), a.fresh, a.check)
