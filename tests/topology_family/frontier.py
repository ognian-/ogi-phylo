"""Cross-check A3/B3 native family artifacts and tabulate paired costs.

Run python3 -B tests/topology_family/frontier.py RUN/baseline R21_ARCHIVE METRICS.tsv.
The independent score and coverage checks run separately.
"""

import argparse
from collections import Counter
from pathlib import Path

from campaign import data, masks, replay, rows, samples, table
from optimal import check, expand


def contracted(witness, names):
    graph = replay.native(witness)
    _, children, root, _, _ = replay.parse_tree(graph, literal=True)
    ranks = {name.encode(): 1 << i for i, name in enumerate(names)}
    keep = {child for parent, _, child, mutations in graph.edges if parent != root and mutations}
    found = set()

    def visit(node):
        if not children[node]:
            return ranks[graph.names[node]]
        mask = sum(map(visit, children[node]))
        if node in keep:
            found.add(mask)
        return mask

    check(visit(root) == (1 << len(names)) - 1, "wrong tips")
    return found


def audit(base, validation):
    for d, score, n, common in (("d7", 4247, 21870, 94), ("d8", 2217, 162, 44)):
        dag = data(base / d / "dag.json")
        proof = data(base / d / "RESULT.json")
        counts = data(base / f"count-{d}/RESULT.json")
        names = counts["mask_order"]
        full = (1 << len(names)) - 1
        check(dag["minimum_changes"] == proof["minimum_changes"] == score, d)
        check(counts["distinct_topologies"] == counts["routes"] == str(n), d)
        check(dag["represented_trees"] == proof["represented_trees"] == str(n), d)
        winners = {frozenset(key) - {full} for key in expand(dag, names, n)}
        check(len(winners) == n, "incomplete optimal family")
        universal = frozenset.intersection(*winners)
        check(len(universal) == common, "wrong consensus")
        support = Counter(m for tree in winners for m in tree)
        check(rows(base / f"count-{d}/support.tsv") ==
              [[f"{m:x}", str(v), str(v)] for m, v in sorted(support.items())], "support")
        required = {r["mask"] | (r["mask_high"] << 64) for r in proof["exclusions"]}
        plan = {int(m, 16) for _, m in rows(base / f"plan-{d}/hierarchy.tsv")}
        check(len(required) == proof["forced_clades"] and required | {full} == plan and
              required <= universal, "missing or extra compulsory clade")
        query = base / f"query-{d}"
        selected = {t for t in winners if 0x32 in t}
        check(len(selected) == int(data(query / "RESULT.json")["distinct_topologies"]), "condition")
        check(len(list(samples(query))) == 64 and set(samples(query)) <= selected, "bad conditional draws")
        old = contracted(validation / d / "solution/witness.pb", names)
        check(old == masks(rows(base / f"witness-{d}/hierarchy.tsv")[0][1]), "source clades")
        subset = sum(old <= t for t in winners)
        check(data(base / f"bridge-{d}/RESULT.json")["distinct_topologies"] ==
              data(base / f"witness-{d}/RESULT.json")["distinct_topologies"] == str(subset), "intersection")
        print(f"{d} verified {n} optima, {common}/{len(support)} common clades, {subset} witness resolutions")
        del winners, selected

    result = data(base / "d5/RESULT.json")
    original = contracted(validation / "d5/solution/witness.pb", result["mask_order"])
    groups = rows(base / "d5/hierarchy.tsv")
    a, b = [{int(m, 16) for i, m in groups if i == str(branch)} for branch in range(2)]
    check(a == original and len(a & b) == 63, "d5 hierarchy")
    total = int(result["represented_trees"])
    check(result["represented_trees"] == data(base / "d5-star/RESULT.json")["represented_trees"],
          "multiset disagreement")
    check(4 * int(result["covers"][0]["represented_trees"]) == 3 * total, "witness share")
    check(4 * int(data(base / "query-d5/RESULT.json")["selected_trees"]) == total, "d5 branch share")
    check(data(base / "empty-d5/RESULT.json")["selected_trees"] == "0", "incompatible clades")
    check(data(base / "member-d5/RESULT.json")["selected_trees"] == "1", "sample membership")
    print("d5 witness equals the larger family, 63 shared compulsory clades, 3:1 ratio")


def metrics(folder):
    keys = ("work", "peak_bytes", "elapsed_ns")
    for path in sorted(folder.glob("*.json")):
        if path.name.endswith(".verify.json"):
            continue
        a, b = data(path), data(folder / (path.stem + ".verify.json"))
        check(a["complete"] and b["complete"], "incomplete run")
        yield [path.stem, a["operation"], *(r[k] for r in (a, b) for k in keys)]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("table", type=Path)
    args = parser.parse_args()
    audit(args.baseline, args.archive / "candidate/panels/validation/cold")
    table(args.table, "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes verify_elapsed_ns",
          metrics(args.baseline / "metrics"))
