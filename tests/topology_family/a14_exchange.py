"""Audit --exchange on exhaustive small languages and optionally the seven founders.

python3 -B tests/topology_family/a14_exchange.py LARCH3 NEW_WORK_DIR [--archive RESULTS_ROOT]
"""

import argparse
import csv
import json
import random
import subprocess
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import combinations, product
from math import prod
from pathlib import Path

from optimal import DNA, brute, check, clades, trees
from refinements import Panel


PUBLISHED = Path(__file__).resolve().parents[2] / "publication/strassen"


def run(binary, sources, path, *, verify=False, locality=True, extra=(), status=0):
    args = [binary, "verify-symbolic" if verify else "symbolic-topologies",
            "--result" if verify else "--out", path, "--exchange", "--source", sources[0]]
    for source in sources[1:]:
        args.extend(["--union", source])
    if locality:
        args.append("--locality")
    result = subprocess.run([*args, *extra], text=True, capture_output=True, timeout=120)
    check(result.returncode == status, (result.args, result.returncode, result.stderr))
    if status:
        if not verify:
            check(not path.exists() and not list(path.parent.glob(path.name + ".tmp.*")), "partial output")
        return
    record = json.loads(result.stdout)
    check(record["complete"] is True, "incomplete exchange")
    return record


def records(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


@cache
def splits(tree):
    if isinstance(tree, int):
        return frozenset()
    a, b = tree
    pair = tuple(sorted((clades(a)[0], clades(b)[0])))
    return splits(a) | splits(b) | {pair}


def exhaustive(panel, founders, out):
    # Filter *all* rooted binary trees by their named splits. Independently
    # run four-state Sankoff with the original reference on every tree.
    costs = {}
    brute(panel.ref, panel.rows, costs)
    allowed = frozenset.union(*(splits(t) for t in founders))
    legal = {frozenset(clades(t)[1]): costs[clades(t)[1]]
             for t in trees(panel.n) if splits(t) <= allowed}
    minimum = min(legal.values())
    winners = {k for k, v in legal.items() if v == minimum}
    expected = [costs[clades(t)[1]] for t in founders]
    report = json.loads((out / "RESULT.json").read_text())
    check(report["score"] == minimum and int(report["trees"]) == len(legal) and
          int(report["optimal_trees"]) == len(winners), "wrong optimum in founder grammar")
    check(report["global_coverage"] is False and report["mask_order"] == panel.names and
          [item["score"] for item in report["founders"]] == expected, "wrong founder scope or price")

    # The minimal states must be exactly the classes of local subtrees
    # with identical sets of accepting named exteriors.
    tips = {1 << j for j in range(panel.n)}
    contexts = defaultdict(lambda: defaultdict(set))
    for key in winners:
        for m in key | tips:
            local = frozenset(x for x in key if x & m == x)
            contexts[m][local].add(key - local)
    cells = defaultdict(set)
    for m, relation in contexts.items():
        labels = defaultdict(set)
        for t, exteriors in relation.items():
            labels[frozenset(exteriors)].add(t)
        cells[m] = set(map(frozenset, labels.values()))

    states = records(out / "states.tsv")
    rules = records(out / "rules.tsv")
    edges = defaultdict(list)
    for row in rules:
        p, a, b = (int(row[k]) for k in ("state", "left", "right"))
        check(a < p and b < p < len(states), "noncausal rule")
        edges[p].append((a, b))
    derived, spans = [], []
    for i, row in enumerate(states):
        m = int(row["clade"], 16)
        check(i == int(row["state"]), "unindexed state")
        options = [frozenset()] if m in tips else []
        for a, b in edges[i]:
            check(not spans[a] & spans[b] and spans[a] | spans[b] == m, "wrong rule partition")
            options.extend(x | y | {m} for x, y in product(derived[a], derived[b]))
        keys = frozenset(options)
        check(len(options) == len(keys) == int(row["trees"]) and keys in cells[m], "wrong optimal class")
        cells[m].remove(keys)
        spans.append(m)
        derived.append(keys)
    check(not any(cells.values()) and winners == derived[-1], "incomplete optimum")
    common = frozenset.intersection(*legal)
    table = {int(r["clade"], 16): r for r in records(out / "exchange.tsv")}
    check(set(table) == common, "wrong universal clades")
    cuts = {m for m in common if len(set(map(frozenset, contexts[m].values()))) == 1}
    check(cuts == {m for m in table if table[m]["exchangeable"] == "1"}, "wrong exchange cut")
    owner = {x: min(m for m in cuts if m & x == x) for x in frozenset.union(*legal)}
    factors = []
    for m in cuts:
        projections = {frozenset(t for t in k if owner[t] == m) for k in winners}
        check(len(projections) == int(table[m]["local_optima"]), "wrong local projection")
        factors.append(len(projections))
    check(prod(factors) == len(winners), "wrong optimal factorization")

    tags = [frozenset(clades(t)[1]) for t in founders]
    eligible = [v for v in owner if 2 <= sum(v in key for key in tags) < len(tags)]
    bins = Counter()
    for q in combinations(eligible, 3):
        if any(set(q) <= k for k in tags) or any(
                not any(a in k and b in k for k in tags) for a, b in combinations(q, 2)):
            continue
        prices = [v for k, v in legal.items() if set(q) <= k]
        shape = len({min(m for m in common if m & x == x) for x in q})
        parts = len({owner[x] for x in q})
        label = "absent" if not prices else ["at_best", "plus_one", "higher"][min(min(prices) - minimum, 2)]
        bins[shape, parts, label] += 1
    found = {(int(r["structural_parts"]), int(r["optimal_parts"]), col): int(r[col])
             for r in records(out / "locality.tsv")
             for col in ("at_best", "plus_one", "higher", "absent") if int(r[col])}
    check(found == bins, "wrong locality labels")
    return Counter(cases=1, checked_trees=len(costs), strict=minimum < min(expected),
                   mixed=minimum < max(expected), coupled=len(common) - len(cuts), queries=sum(bins.values()))


def tiny(binary, root):
    rng = random.Random(20261221)
    stats = Counter()
    # Concentrate edits on either side of one universal clade. This
    # produces both invalid swaps and wins absent from the source trees.
    for i in range(64):
        n = 2 + i if i < 4 else 6
        width = 1 if i % 2 else 4
        letters = DNA[:2] if i % 3 else DNA
        rows = ["".join(rng.choices(letters, k=width)) for _ in range(n)]
        panel = Panel("A" * width, ["A" * width] * n if i < 4 else rows)
        options = [t for t in trees(n) if i % 3 or n < 6 or 7 in clades(t)[1]]
        founders = rng.choices(options, k=8 if i >= 4 else i + 1)
        sources = []
        for t in founders:
            data, _, _ = panel.witness(tree=t, stem=rng.choice([True, False]))
            source = root / f"tiny-{i}-{len(sources)}.pb"
            source.write_bytes(data)
            sources.append(source)
        out = root / f"tiny-{i}"
        metrics = run(binary, sources, out)
        run(binary, sources, out, verify=True)
        stats.update(exhaustive(panel, founders, out))
        if i == 6:
            for file in sorted(out.iterdir()):
                data = file.read_bytes()
                file.write_bytes(data[:-1])
                run(binary, sources, out, verify=True, status=2)
                file.write_bytes(data)
            run(binary, sources, out, verify=True, status=2, locality=False)
            run(binary, sources[::-1], out, verify=True, status=2)
            reverse = root / "reverse"
            run(binary, sources[::-1], reverse)
            for name in ("rules", "states", "interfaces", "exchange", "locality"):
                check((reverse / f"{name}.tsv").read_bytes() == (out / f"{name}.tsv").read_bytes(),
                      "founder order changed a derived table")
            altered = root / "foreign.pb"
            panel.ref = "C" * width
            altered.write_bytes(panel.witness(tree=founders[0])[0])
            run(binary, [*sources[:-1], altered], root / "bad-ref", status=2)
            panel.ref = "A" * width
            old = panel.rows[0]
            panel.rows[0] = ("A" if old[0] != "A" else "C") + old[1:]
            altered.write_bytes(panel.witness(tree=founders[0])[0])
            run(binary, [*sources[:-1], altered], root / "bad-site", status=2)
            panel.rows[0] = old
            panel.names[0] = "foreign"
            altered.write_bytes(panel.witness(tree=founders[0])[0])
            run(binary, [*sources[:-1], altered], root / "bad-name", status=2)
            run(binary, sources, root / "short", extra=["--work", str(metrics["work"] // 10)], status=3)
    check(stats["strict"] and stats["coupled"] and stats["queries"], "weak tiny controls")
    print(dict(stats))


def historical(binary, archive, root):
    archive = archive / "atg-horizons.MyeWrJQf"
    ledger = (archive / "signal/anchors.json").read_bytes()
    check(sha256(ledger).hexdigest() == "3b5403f8d5cdf3deb5952cd2f3f8f7cfae2c9ad31653a46e8cdade953749662e",
          "changed founder ledger")
    winners = [r for r in json.loads(ledger) if r["score"] == 629]
    sources = [archive / r["witness"] for r in winners]
    check(len(sources) == 7 and all(sha256(p.read_bytes()).hexdigest() == r["sha256"]
                                    for p, r in zip(sources, winners, strict=True)), "foreign panel")
    timing = []
    for mode in ("grammar", "locality"):
        out = root / mode
        for verify in (False, True):
            record = run(binary, sources, out, verify=verify, locality=mode == "locality")
            timing.append([mode, record["operation"], record["work"], record["peak_bytes"],
                           record["elapsed_ns"], sum(p.stat().st_size for p in out.iterdir())])
        report = json.loads((out / "RESULT.json").read_text())
        check(report["score"] == 629 and int(report["optimal_trees"]) == 2756148702220415328583680000 and
              report["states"] == 1115 and report["rules"] == 980 and report["nontrivial_factors"] == 36,
              "wrong archived exchange result")
        for table in ("exchange", "interfaces", "states", "rules"):
            check((out / f"{table}.tsv").read_bytes() == (PUBLISHED / f"d10-{table}.tsv").read_bytes(),
                  f"changed {table}")
    expected = records(PUBLISHED / "d10-locality.tsv")
    actual = records(root / "locality/locality.tsv")
    check(all(r["higher"] == "0" for r in actual), "unexpected higher triple")
    check([[r["structural_parts"], r["optimal_parts"], r["at_best"], r["plus_one"], r["absent"]]
           for r in actual] == [list(row.values()) for row in expected], "changed locality counts")
    for option in ("--max-limbs", "--memory-mib"):
        run(binary, sources, root / "limited", extra=[option, "1"], status=3)
    run(binary, sources, root / "late", extra=["--work", str(timing[-2][2] - 1)], status=3)
    with (root / "benchmark.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["mode", "operation", "work", "peak_bytes", "elapsed_ns", "artifact_bytes"])
        writer.writerows(timing)
    print("Seven founders match in both modes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    args.out.mkdir()
    tiny(args.binary, args.out)
    if args.archive:
        historical(args.binary, args.archive, args.out)


if __name__ == "__main__":
    main()
