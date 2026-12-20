#!/usr/bin/env python3
"""Measure target-condition violations on the 82 archived d10 optimizer trials.

Run python3 -B tests/topology_family/signals.py A4_RUN OUT.tsv [--joint FILE]
[--frontier A6_RUN/target-d10]. The frontier supplies its own joint file.
The decisions are premises. Check the proofs and partition separately
with target.py, joint.py, pairs.py and profiles.py.
This script recovers named clades and all original-column costs from each
literal tree, including polytomies and the edge from the reference.
For a polytomy the partition label describes its displayed clades only.
Each pair failure lists rank/first/second/branch, using p for a perfect
site and x for positive excess. Partition mismatches count required clades
absent plus forbidden clades present, minimized over unexcluded leaves.
The frontier leaf is recorded before any exclusion by its price. Pair distance
counts changed answers relative to the 629 incumbent on sites involved in
at least one rejected branch with positive mass before the pair tests.
"""

import argparse
import csv
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from statistics import correlation, mean

from campaign import data, table
from independent import dataset, hierarchy, replay
from optimal import check


def measurements(path, ranks, identity, columns):
    g = replay.native(path)
    obs, children, ua, total, ua_cost = replay.parse_tree(g, literal=True)
    check(replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id) == identity,
          f"changed observations in {path}")
    root, = children[ua]
    order = [root]
    for v in order:
        order.extend(children[v])
    descendants, profiles = {}, {}
    costs = [0] * (len(columns) + 1)
    reference = [0] + [col[0] for col in columns]
    states = (1, 2, 4, 8)
    for v in reversed(order):
        children_v = children[v]
        if not children_v:
            descendants[v] = 1 << ranks[g.names[v]]
            profiles[v] = dict(obs[g.names[v]])
            continue
        check(len(children_v) >= 2, "internal unary node")
        descendants[v] = sum(descendants[c] for c in children_v)
        # Each child charges one change outside its minimizing set. A state
        # supported by the most children is therefore optimal at the parent.
        # Missing sparse entries are singleton reference sets.
        support = {}
        for child in children_v:
            for site, palette in profiles.pop(child).items():
                if site not in support:
                    support[site] = [len(children_v) if b == reference[site] else 0 for b in states]
                votes = support[site]
                for i, base in enumerate(states):
                    votes[i] += bool(base & palette) - (base == reference[site])
        profile = {}
        for site, votes in support.items():
            best = max(votes)
            costs[site] += len(children_v) - best
            palette = sum(base for base, hits in zip(states, votes) if hits == best)
            if palette != reference[site]:
                profile[site] = palette
        profiles[v] = profile
    for site, palette in profiles[root].items():
        costs[site] += not (palette & reference[site])
    check(sum(costs) == total, f"nonminimal internal states in {path}")
    # Every literal is fixed-tree optimal, so its mutation ledger must
    # attain the independent minimum separately in every column.
    events = Counter(s for *_, mutations in g.edges for s, _ in mutations)
    check(all(events[s] == costs[s] for s in range(1, len(costs))), f"event mismatch in {path}")
    return total, ua_cost, set(descendants.values()), costs


def partitions(columns):
    patterns = defaultdict(list)
    for site, col in enumerate(columns, 1):
        # Bit zero denotes the UA, all other bits use named leaf order.
        groups = defaultdict(int)
        for i, state in enumerate(col):
            groups[state] |= 1 << i
        patterns[tuple(sorted(groups.values()))].append(site)
    return {sites[0]: (parts, sites) for parts, sites in patterns.items()}


def decisions(path, groups):
    conditions = {}
    with path.open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            check(row["target"] == "628", "foreign target")
            if row["rejected"] == "0":
                continue
            check(row["rejected"] == "1" and row["record"] in ("perfect", "positive"),
                  "expected an open target and binary decisions")
            site = int(row["site"])
            parts, copies = groups[site]
            check(int(row["states"]) == len(parts) and int(row["weight"]) == len(copies), "partition mismatch")
            # A rejected positive-excess branch mandates a perfect site.
            perfect = row["record"] == "positive"
            check(conditions.setdefault(site, perfect) == perfect, "contradictory site decisions")
    return conditions


def listing(sites):
    return ",".join(map(str, sorted(sites)))


def frontier_measurements(folder, plan, groups, required, tests):
    """Apply the Boolean decisions to the actual clades of each tree."""
    meta = data(folder / "frontier.json")
    prior, report = data(plan / "RESULT.json"), data(folder / "RESULT.json")
    check(meta["conditional"] and meta["ceiling"] == report["conditional_upper"] == 628
          and meta["source_sha256"] == prior["source_sha256"]
          and all(prior[k] == report[k] for k in ("source_sha256", "reference_sha256",
                                                  "observations_sha256", "mask_order"))
          and (folder / "hierarchy.tsv").read_bytes() == (plan / "hierarchy.tsv").read_bytes(),
          "foreign frontier")
    binary = {s: next(m >> 1 for m in g if not m & 1) for s, (g, _) in groups.items() if len(g) == 2}
    fixed = {binary[s]: perfect for s, perfect in tests.items() if s in binary}
    fields = ("pp", "px", "xp", "xx")
    pairs, active, closure, leaves, candidates = [], set(), {}, {}, set()
    with (folder / "masses.tsv").open() as stream:
        for i, row in enumerate(csv.DictReader(stream, delimiter="\t"), 1):
            a, b, flags = int(row["first"]), int(row["second"]), int(row["rejected"])
            check(i == int(row["rank"]) and a in binary and b in binary and 0 <= flags < 16, "pair fields")
            pairs.append((a, b, flags))
            # Compare the incumbent on distinct sites in rejected branches
            # with positive A5 mass. Avoid counting a site once per clause.
            if any(flags & (1 << j) and int(row[k]) for j, k in enumerate(fields)):
                active.update((a, b))
    check(len(pairs) == meta["pair_count"] and sum(f.bit_count() for _, _, f in pairs)
          == meta["pair_cases_rejected"], "pair count mismatch")
    with (folder / "closure.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            s = int(row["site"])
            check(row["target"] == "628" and s in binary and row["record"] in ("perfect", "positive"),
                  "closure fields")
            candidates.add(s)
            if int(row["rejected"]):
                check(s not in closure, "contradictory closure")
                closure[s] = row["record"] == "positive"
    check(sum(closure.values()) == meta["closure_required"]
          and len(closure) - sum(closure.values()) == meta["closure_forbidden"], "closure count mismatch")

    def parse(text):
        return {int(x, 16) for x in text.split(",")} if text != "-" else set()

    with (folder / "partitions.tsv").open() as stream:
        for i, row in enumerate(csv.DictReader(stream, delimiter="\t"), 1):
            check(int(row["leaf"]) == i, "unordered frontier leaf")
            leaves[i] = (parse(row["required"]), parse(row["forbidden"]), int(row["mass"]))
    total = sum(v for _, _, v in leaves.values())
    check(len(leaves) == meta["partition_count"] and total == int(meta["closed_residual"]), "partition count")
    excluded = set()
    if "partitions_rejected" in meta:
        # Price rows follow the partition order. Check that the signed sites
        # agree with each leaf, including absences implied by crossing.
        with (folder / "prices.tsv").open() as stream:
            prices = list(csv.DictReader(stream, delimiter="\t"))
        check(len(prices) == len(leaves), "missing price rows")
        for i, row in enumerate(prices, 1):
            need, ban, _ = leaves[i]
            zero = {s for s in candidates if binary[s] in need}
            paid = {s for s in candidates if binary[s] in ban
                    or any(binary[s] & m not in (0, m, binary[s]) for m in need)}
            check(row["record"] == "partition" and row["target"] == "628" and row["rejected"] in ("0", "1")
                  and row["perfect"] == (listing(zero) or "-") and row["positive"] == (listing(paid) or "-"),
                  "price row differs from partition")
            if row["rejected"] == "1":
                excluded.add(i)
        remaining = sum(v for i, (_, _, v) in leaves.items() if i not in excluded)
        check(len(excluded) == meta["partitions_rejected"] and remaining == int(meta["priced_residual"]),
              "partition price totals")
        print("Price exclusions", sorted(excluded))
    print("Distinct sites in rejected nonempty branches", len(active))
    print("Frontier mass fractions", {i: v / total for i, (_, _, v) in leaves.items()})

    def measure(present, costs, incumbent):
        yes = {s for s, mask in binary.items() if mask in present}
        check(all((costs[s] == 1) == (s in yes) for s in binary), "pair site cost mismatch")
        failed = []
        for i, (a, b, flags) in enumerate(pairs, 1):
            branch = 2 * int(a not in yes) + int(b not in yes)
            if flags & (1 << branch):
                failed.append(f"{i}/{a}/{b}/{fields[branch]}")
        extra = {s for s, value in closure.items() if (s in yes) != value}
        mismatch = {i: len(need - present) + len(ban & present) for i, (need, ban, _) in leaves.items()}
        matches = [i for i, distance in mismatch.items() if not distance]
        prior_ok = required <= present and all((mask in present) == value for mask, value in fixed.items())
        check(len(matches) == int(prior_ok and not failed and not extra), "partition vs clause disagreement")
        changed = present ^ incumbent
        different = {s for s in active if binary[s] in changed}
        distance = min((n for i, n in mismatch.items() if i not in excluded), default=None)
        return dict(pair_failures=",".join(failed), closure_failures=listing(extra),
                    frontier_leaf=matches[0] if matches else "",
                    price_rejected=int(matches[0] in excluded) if matches and "priced_residual" in meta else "",
                    partition_mismatches=distance,
                    pair_distance=len(different), pair_differences=listing(different))

    return measure


def audit(run, joint, frontier=None, *, memo=None):
    search, plan = run / "search", run / "target-d10"
    names, columns, masks, upper, identity = dataset(search / "warm/original/search/source.pb", plan)
    check(upper == 629 and data(plan / "RESULT.json")["conditional_upper"] == 628, "wrong target")
    ranks = {name.encode(): i for i, name in enumerate(names)}
    required = set(hierarchy(len(names), masks)) - {masks[-1]}
    groups = partitions(columns)
    a4 = decisions(plan / "target.tsv", groups)
    check(len(required) == 14 and len(a4) == 10 and not any(a4.values()), "wrong A4 premises")
    if frontier:
        saved = frontier / "joint.tsv"
        check(not joint or joint.read_bytes() == saved.read_bytes(), "changed joint decisions")
        joint = saved
    tests = decisions(joint, groups) if joint else a4
    check(a4.items() <= tests.items(), "joint results omit A4 conditions")
    binary = {s: next(m >> 1 for m in groups[s][0] if not m & 1)
              for s in tests if len(groups[s][0]) == 2}
    sites = sorted(i for s in tests for i in groups[s][1])
    print("A4 excluded perfect sites", sorted(a4))
    print("Additional decisions (True requires perfection)", {s: tests[s] for s in sorted(tests.keys() - a4.keys())})
    # Comparing frontiers can reuse the fixed-tree DP for the same literal
    # and observation basis. Always rehash the actual files in each pass.
    if memo is None:
        memo = {}

    def measure_tree(path, pin):
        key = (identity, pin)
        if key not in memo:
            memo[key] = measurements(path, ranks, identity, columns)
        return memo[key]

    output = []
    if frontier:
        measure = frontier_measurements(frontier, plan, groups, required, tests)
        path = search / "warm/original/search/source.pb"
        pin = sha256(path.read_bytes()).hexdigest()
        check(pin == data(plan / "RESULT.json")["source_sha256"], "wrong incumbent")
        incumbent = measure_tree(path, pin)[2]
    with (search / "optimize.tsv").open() as stream:
        for trial in csv.DictReader(stream, delimiter="\t"):
            case, seed, mode = trial["case"], trial["seed"], trial["mode"]
            folder = search / case / seed / mode / "search"
            for phase, name, key in (("before", "source", "start"), ("after", "witness", "witness")):
                path = folder / f"{name}.pb"
                pin = sha256(path.read_bytes()).hexdigest()
                check(pin == trial[f"{key}_sha256"], "archive digest mismatch")
                score, ua, present, costs = measure_tree(path, pin)
                check(score == int(trial[phase]) and ua == int(trial[phase + "_ua"]), "literal score mismatch")
                check(len(required & present) == int(trial["target_" + phase]), "compulsory clade mismatch")
                violations, surplus = set(), 0
                for s, must_be_perfect in tests.items():
                    parts, copies = groups[s]
                    check(all(costs[i] == costs[s] for i in copies), "unequal partition costs")
                    excess = costs[s] - (len(parts) - 1)
                    if s in binary:
                        check((binary[s] in present) == (excess == 0), "binary clade does not match score")
                    if (excess == 0) != must_be_perfect:
                        violations.add(s)
                    if s in a4:
                        surplus += len(copies) * max(0, excess - 1)
                output.append(dict(case=case, seed=seed, mode=mode, phase=phase, score=score,
                                   missing_14=len(required - present),
                                   forbidden_binary=listing(violations & binary.keys() & a4.keys()),
                                   missing_multistate=listing((violations & a4.keys()) - binary.keys()),
                                   joint_extra_violations=listing(violations - a4.keys()), a4_surplus=surplus,
                                   **{f"site_{s}": costs[s] for s in sites}))
                if frontier:
                    output[-1].update(measure(present, costs, incumbent))
                output[-1]["sha256"] = pin
    check(len(output) == len({(r["case"], r["seed"], r["mode"], r["phase"]) for r in output}) == 164,
          "incomplete trial ledger")
    return output


def summary(records):
    frontier = "frontier_leaf" in records[0]
    for phase in ("before", "after"):
        rows = [r for r in records if r["phase"] == phase]
        print(phase, len(rows), "trees, reporting violation counts by category")
        for field in ("missing_14", "forbidden_binary", "missing_multistate", "joint_extra_violations"):
            print(field, sum(bool(row[field]) for row in rows))
        for r in rows:
            if r["joint_extra_violations"]:
                print("joint", r["case"], r["seed"], r["mode"], r["score"], r["joint_extra_violations"])
        if frontier:
            print(phase, "partition labels", Counter(r["frontier_leaf"] or "outside" for r in rows))
            print(phase, "price exclusions", Counter(r["frontier_leaf"] for r in rows if r["price_rejected"]))
            print(phase, "pair distance from incumbent", Counter(r["pair_distance"] for r in rows))
            print(phase, "pair failures", Counter(r["pair_failures"] for r in rows if r["pair_failures"]))
            failing = {r["sha256"] for r in rows if r["pair_failures"]}
            print(phase, "distinct tree files violating a pair", len(failing))
            print(phase, "closure failures", Counter(r["closure_failures"] for r in rows if r["closure_failures"]))
    columns = [k for k in records[0] if k.startswith("site_")]
    best = [r for r in records if r["phase"] == "after" and r["score"] == 629]
    incumbent, = [r for r in records if r["case"] == "warm" and r["mode"] == "original" and r["phase"] == "before"]
    patterns = Counter(tuple((k, r[k] - incumbent[k]) for k in columns if r[k] != incumbent[k]) for r in best)
    print("629 outcomes by site-charge differences from incumbent", patterns)
    if frontier:
        print("629 outcomes by starting leaf", Counter(a["frontier_leaf"] or "outside"
              for a, b in zip(records[::2], records[1::2]) if b["score"] == 629))
        print("629 outcomes by final leaf", Counter(r["frontier_leaf"] or "outside" for r in best))
    # The binary failure indicators may be constant. An exploratory alternative
    # uses the charge above the A4 mandatory floors across all matching columns.
    # Restrict to released starts and compare against initial score alone.
    for case in ("warm", "cold"):
        rows = [r for r in records if r["case"] == case and r["mode"] not in ("original", "natural")]
        after = [r["score"] for r in rows[1::2]]
        fields = ("a4_surplus", "score")
        if frontier:
            fields += ("missing_14", "partition_mismatches", "pair_distance")
        for field in fields:
            before = [r[field] for r in rows[::2]]
            if None in before:
                continue
            value = round(correlation(before, after), 4) if len(set(before)) > 1 and len(set(after)) > 1 else None
            print(case, len(before), "released starts", field, "mean", mean(before), "r with final score", value)
            # Compare the unlocked and locked trials for a single policy and
            # seed. Score a prediction only when neither comparison is tied.
            pairs = {(r["mode"], r["seed"]): (r[field], y) for r, y in zip(rows[::2], after)}
            wins = losses = 0
            for (mode, seed), (x, y) in pairs.items():
                if mode.endswith("-locked"):
                    continue
                u, v = pairs[mode + "-locked", seed]
                wins += (x - u) * (y - v) > 0
                losses += (x - u) * (y - v) < 0
            print("Lower initial", field, "predicted", wins, "better,", losses, "worse,",
                  len(pairs) // 2 - wins - losses, "tied on either measure")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--joint", type=Path)
    parser.add_argument("--frontier", type=Path)
    args = parser.parse_args()
    records = audit(args.run, args.joint, args.frontier)
    table(args.output, " ".join(records[0]), (row.values() for row in records))
    summary(records)
