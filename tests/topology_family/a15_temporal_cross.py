"""Cross-lineage donor subsets for all matched A15 d10 perturbation panels.

python3 -B tests/topology_family/a15_temporal_cross.py RESULTS_ROOT FOUNDER_DIR OUT LARCH3
"""
import argparse
import json
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from a13_response_junction import Fitch
from a14_exchange import run
from a15_temporal_donors import prices
from a15_temporal_witness import rows
from campaign import table
from independent import dataset
from optimal import check
from signals import measurements


def cross(source, folder, out, native):
    plan = source / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    anchor = source / "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"
    names, columns, _, _, identity = dataset(anchor, plan)
    ranks = {name.encode(): i for i, name in enumerate(names)}
    f = Fitch(columns)
    data = defaultdict(list)
    for r in rows(folder / "starts.tsv"):
        data[r["radius"], int(r["rep"]), r["group"]].append(r)
    direct = {r["start"]: r for r in rows(folder / "direct.tsv")}
    check(len(data) == 15 and len(direct) == 105, "wrong panel")
    all_subsets = []
    summaries = []
    transfers = defaultdict(list)
    for i, (tag, cases) in enumerate(sorted(data.items())):
        cases.sort(key=lambda r: r["lineage"])
        labels = [r["lineage"] for r in cases]
        check(len(cases) == len(set(labels)) == 7, "duplicate history")
        trees, files = [], []
        for r in cases:
            t = frozenset(int(c, 16) for c in r["clades"].split(","))
            path = folder / "starts" / (r["start"] + ".pb")
            check(sha256(path.read_bytes()).hexdigest() == direct[r["start"]]["input"], "wrong start")
            score, ua, clades, _ = measurements(path, ranks, identity, columns)
            check(score == int(r["score"]) and not ua and
                  t == {m for m in clades if 1 < m.bit_count() < len(names)}, "wrong named tree")
            trees.append(t)
            files.append(path)
        found, joins = prices(trees, f, len(names))
        costs = {}
        for price, hits in found.items():
            for s in range(1, 128):
                if hits >> s & 1:
                    costs[s] = price
        check(len(costs) == 127 and all(costs[1 << j] == int(r["score"]) for j, r in enumerate(cases)),
              "wrong price panel")
        target = costs[127]
        check(target == min(costs.values()), "lost a superset")
        winners = [s for s in costs if costs[s] == target]
        minimal = []
        for mask, price in sorted(costs.items()):
            members = [j for j in range(7) if mask >> j & 1]
            parents = [costs[mask ^ (1 << j)] for j in members if mask != 1 << j]
            check(not parents or price <= min(parents), "non-monotone acquisition")
            if price == target and (not parents or price < min(parents)):
                minimal.append(mask)
            all_subsets.append([*tag, mask, len(members), ",".join(labels[j] for j in members), price,
                                min(parents) - price if parents else "-", int(mask in minimal)])
        stage = out / f"cross-{i:02d}"
        producer = run(native, files, stage, locality=False)
        audit = run(native, files, stage, verify=True, locality=False)
        result = json.loads((stage / "RESULT.json").read_bytes())
        check(result["score"] == target and result["inside_joins"] == joins, "wrong native chart")
        pair = (1 << labels.index("52-menu")) | (1 << labels.index("57-menu"))
        selection = [files[j] for j in range(7) if pair >> j & 1]
        pair_out = out / f"pair-{i:02d}"
        offer = run(native, selection, pair_out, locality=False)
        verify = run(native, selection, pair_out, verify=True, locality=False)
        report = json.loads((pair_out / "RESULT.json").read_bytes())
        check(report["score"] == costs[pair], "pair price mismatch")
        if tag[0] in ("near", "far"):
            for mask, price in costs.items():
                if mask.bit_count() == 2:
                    label = ",".join(labels[j] for j in range(7) if mask >> j & 1)
                    transfers[label].append(price - target)
        best = [min(v for s, v in costs.items() if s.bit_count() == k) for k in range(1, 4)]
        summaries.append([*tag, *best, costs[pair], target, len(winners), len(minimal),
                          min(s.bit_count() for s in minimal), sum(s & pair != pair for s in minimal),
                          min(int(direct[r["start"]]["after"]) for r in cases),
                          sum(int(direct[r["start"]]["work"]) for r in cases),
                          joins, result["optimal_trees"], producer["work"], audit["work"],
                          max(producer["peak_bytes"], audit["peak_bytes"]),
                          offer["work"], verify["work"], report["optimal_trees"]])
    table(out / "temporal-transfer.tsv",
          "lineages panels hits regret max_regret",
          [[k, len(x), x.count(0), sum(x), max(x)] for k, x in sorted(transfers.items())])
    table(out / "temporal-subsets.tsv",
          "radius rep group mask members lineages price strict_gain minimal", all_subsets)
    table(out / "temporal-cross.tsv",
          "radius rep group best1 best2 best3 old_pair best ties supports fewest without_pair "
          "best_direct direct_work joins optima native_work replay_work bytes pair_work pair_replay pair_optima", summaries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("founders", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("native", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    cross(args.source, args.founders, args.out, args.native)


if __name__ == "__main__":
    main()
