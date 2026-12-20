"""Audit the A2/B2 joins between commands and tabulate the research baseline.

python3 -B tests/topology_family/campaign.py CAMPAIGN NEW_REPORT_DIRECTORY
"""

import argparse
import csv
import json
from collections import Counter
from hashlib import sha256
from pathlib import Path

from independent import replay
from optimal import check, expand


def data(path):
    return json.loads(path.read_bytes())


def rows(path):
    return [s.split("\t") for s in path.read_text().splitlines()]


def table(path, heading, records):
    with path.open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(heading.split())
        writer.writerows(records)


def original(path):
    g = replay.native(path)
    obs, children, root, score, ua = replay.parse_tree(g, literal=True)
    ref, observations = replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id)
    return ref, observations, score, ua


def masks(text):
    return frozenset(int(m, 16) for m in text.split(",") if m)


def samples(folder):
    for i, (index, line) in enumerate(rows(folder / "samples.tsv")):
        check(int(index) == i, "unordered sample")
        yield masks(line)


def families(root):
    for d, minimum, n, common in (("d8", 2217, 162, 44), ("d9", 1770, 3, 17)):
        dag = data(root / d / "dag.json")
        proof = data(root / d / "RESULT.json")
        counts = data(root / f"count-{d}/RESULT.json")
        check(dag["minimum_changes"] == proof["minimum_changes"] == minimum, d)
        check(counts["distinct_topologies"] == counts["routes"] == str(n), d)
        names = counts["mask_order"]
        full = (1 << len(names)) - 1
        winners = {frozenset(key) - {full} for key in expand(dag, names, n)}
        check(len(winners) == n, "incomplete optimal family")
        universal = frozenset.intersection(*winners)
        check(len(universal) == common, "wrong consensus")
        support = Counter(m for tree in winners for m in tree)
        check(rows(root / f"count-{d}/support.tsv") ==
              [[f"{m:x}", str(v), str(v)] for m, v in sorted(support.items())], "support")
        if d == "d9":
            required = {r["mask"] for r in proof["exclusions"]}
            extra = {r["mask"] for r in proof["conditional"]["bounds"] if r["omission"] > minimum}
            check(len(extra) == 6 and universal == required | extra and proof["examined"] == 3, "d9")
        else:
            check({r["mask"] for r in proof["exclusions"]} < universal, "missing compulsory clade")
        query = root / f"query-{d}"
        condition = int((query / "conditions.tsv").read_text(), 16)
        selected = {t for t in winners if condition in t}
        check(len(selected) == int(data(query / "RESULT.json")["distinct_topologies"]), "condition")
        check(set(samples(query)) <= selected, "bad conditional draws")
        check(data(root / f"member-{d}/RESULT.json")["distinct_topologies"] == "1", "membership")
        for kind in (["refine", "union"] if d == "d8" else ["refine"]):
            family = root / f"{kind}-{d}"
            result = data(family / "RESULT.json")
            check(result["mask_order"] == names, "inconsistent ranks")
            parts = [{t for t in winners if masks(line) <= t}
                     for _, line in rows(family / "hierarchy.tsv")]
            for subset, value in enumerate(result["intersection_counts"], 1):
                group = [part for i, part in enumerate(parts) if subset & (1 << i)]
                check(len(set.intersection(*group)) == int(value), "overlap")
            pooled = set.union(*parts)
            check(len(pooled) == int(result["distinct_topologies"]), "union")
            check(set(samples(family)) <= pooled, "draw outside verified union")
            print(d, kind, "verified", len(pooled), "of", n, "global optima")


def search(root):
    for tag in ("d1", "d3", "d4", "d10", "d8-cold", "d10-cold"):
        pin = None
        for arm in ("original", "71", "181", "293", "409"):
            folder = root / "search" / tag / arm
            result = data(folder / "RESULT.json")
            before = original(folder / "source.pb")
            after = original(folder / "witness.pb")
            pin = pin or before[:2]
            check(pin == before[:2] == after[:2] ==
                  (result["reference_sha256"], result["observations_sha256"]), "changed observations")
            check(after[2:] == (result["upper_bound"], result["actual_UA"]), "optimizer score")
            check(after[2] <= before[2], "lost incumbent")
            if arm != "original":
                drawn = folder.with_name(arm + "-draw")
                check((drawn / "sample.pb").read_bytes() == (folder / "source.pb").read_bytes(),
                      "optimizer missed the sampled tree")
                check(int(rows(drawn / "scores.tsv")[0][2]) == before[2], "draw score")
            t = result["trajectory"]
            check(t["audited"] and t["literal_start"] and t["work_limit"] == 50_000_000, "settings")
            yield [tag, arm, *before[2:], *after[2:], result["stop"], t["work"], t["audit_work"],
                   result["wall_ns"], sha256((folder / "witness.pb").read_bytes()).hexdigest()]


def measurements(root):
    for folder in sorted(root.glob("*/RESULT.json")):
        tag = folder.parent.name
        first = data(root / "metrics" / f"{tag}.json")
        second = data(root / "metrics" / f"{tag}.verify.json")
        check(first["complete"] and second["complete"], tag)
        yield [tag, first["operation"], *(v[k] for v in (first, second)
                                        for k in ("work", "peak_bytes", "elapsed_ns"))]


def probes(root):
    plans = Path(__file__).resolve().parents[2] / "docs/optimal-topologies/results/plans.tsv"
    expected = {row[0]: int(row[-1]) for row in rows(plans)[1:]}
    for d in ("d9", "d8", "d7", "d5", "d10"):
        folder = root / f"refine-{d}"
        result = data(folder / "RESULT.json")
        score = data(root / "scores" / f"{d}.json")
        check(int(result["distinct_topologies"]) == expected[d], d)
        check(result["observations_sha256"] == score["observations_sha256"] and
              result["source_sha256"] == score["witness_sha256"], d)
        check(score["verified"] and score["globally_optimal"] == (d != "d10"), d)
        check(len(rows(folder / "scores.tsv")) == 64 == len(list(samples(folder))), d)
        check({int(s[2]) for s in rows(folder / "scores.tsv")} == {score["upper_bound"]}, d)
        denom = int(result["expected_fraction_denominator"])
        check(denom == expected[d] ** 2, d)
        for policy, depth, mask, outcomes, num in rows(folder / "probes.tsv"):
            check(0 < int(num) <= denom, "invalid survival fraction")
            yield [d, policy, depth, mask, outcomes, num, denom, f"{int(num)/denom:.12f}"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir()
    families(args.campaign)
    table(args.out / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work "
          "verify_peak_bytes verify_elapsed_ns", measurements(args.campaign))
    table(args.out / "probes.tsv", "case policy depth mask outcomes numerator denominator fraction",
          probes(args.campaign))
    table(args.out / "search.tsv", "case arm before before_ua after after_ua stop work audit_work "
          "wall_ns witness_sha256", search(args.campaign))
    print("All recorded families, samples, search witnesses and metrics passed")


if __name__ == "__main__":
    main()
