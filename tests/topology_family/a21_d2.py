#!/usr/bin/env python3
"""Reconstruct the native A21 d2 tables from the frozen independent A20 controls."""
import argparse
from collections import Counter, defaultdict
from itertools import combinations, product
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_d2_report import table
from a20_d2 import check, ledger, records
from grammar import PUBLICATION

ARMS = ("native", "sites", "absent", "once")
KEYS = ("box", "prefix", "stage", "target")
BINS = ("tail", "one", "two", "three")


def junctions(row, stages, box, order):
    """Use sets of branch IDs rather than bitwise masks for duplicate grants."""
    site_map = defaultdict(set)
    duplicates = set()
    for s, m, cuts in row["probes"]:
        if len(cuts) > 1:
            duplicates.add(s)
        for x in cuts:
            site_map[x].add(s)
    owners = dict(row["events"])
    found = set()
    result = []
    peak = Counter()
    for j, (node, children) in enumerate(row["parts"]):
        n = len(children)
        all_tips = frozenset(range(n+1))
        choices = defaultdict(list)
        members = {}
        for cut, w in owners[node]:
            local = frozenset(i for i, x in enumerate(children) if x & cut)
            check(sum(children[k] for k in local) == cut and len(site_map[cut]) == w,
                  "bad archived grant")
            members[local] = site_map[cut]
            for s in site_map[cut]:
                choices[s].append(local)
        check(found.isdisjoint(choices), "multiple grant owners")
        found.update(choices)
        feasible = []
        for p in range(n+1):
            def orient(x):
                return all_tips - x if p in x else x
            if all(not orient(x).isdisjoint(orient(y))
                   for cuts in choices.values() for x, y in combinations(cuts, 2)):
                feasible.append((sum(len(orient(x)) for x in members), p))
        cost, pivot = min(feasible)
        def root(x):
            return all_tips - x if pivot in x else x
        check(len(duplicates.intersection(choices)) <= 24, "unexpected scalar fallback")
        result.append([box, j, n+1, pivot, len(feasible), len(members), len(duplicates.intersection(choices)),
                       sum(len(v & duplicates) for v in members.values()), cost])
        excluded = set()
        inactive = set()
        for digit in (*order, "0"):
            for mode in ("sites", "once"):
                marks = {root(x): (v & duplicates)-inactive for x, v in members.items() if v-inactive}
                if mode == "once":
                    marks.update({root(x): set() for x in excluded})
                for x in marks:
                    pending = set().union(*(v for y, v in marks.items() if x <= y))
                    peak[mode] = max(peak[mode], len(pending))
            if digit == "0":
                break
            stage = stages[int(digit)-1]
            inactive.update(stage["remove"])
            owner, first, second = stage["mark"]
            if owner != node:
                continue
            left = frozenset(i for i in all_tips if first >> i & 1)
            right = frozenset(i for i in all_tips if second >> i & 1)
            free = all_tips-left-right
            check(len(free) <= 8, "wide excluded projection")
            for k in range(len(free)+1):
                for part in combinations(free, k):
                    excluded.add(left.union(part))
            check(len(excluded)+len(members) <= 127, "unexpected exclusion fallback")
    return result, peak


def enumerate_plans(box, order, incoming, labels):
    base = labels[0]["row"][3]
    rows = []
    for digits in product((2, 3, 4), repeat=len(order)):
        prefix, t, total = 0, base, 0
        for digit, h in zip(order, digits):
            j = int(digit)
            record = incoming[box, prefix, j, t]
            total += sum(int(record[k]) for k in BINS[1:h])
            t += (h-2)*len(labels[j-1]["remove"])
            prefix |= 1 << (j-1)
        total += int(incoming[box, prefix, 0, t]["tail"])
        rows.append((total, "".join(map(str, digits))))
    return sorted(rows)


def verify(run, data, write=False):
    prior = data/"larch3-A20-B20.Y4qyDlQF/d2"
    earlier = data/"larch3-A19-B19.eMcgLgLA/d2"
    source = run/"all"
    for src in sorted((prior/"all").glob("*.tsv")):
        if src.name not in ("thresholds-cover.tsv", "thresholds-paths.tsv"):
            check(src.read_bytes() == (source/src.name).read_bytes(), "changed control "+src.name)
    old = ledger(prior/"all/thresholds-cover.tsv", ("box",))
    control = ledger(source/"thresholds-cover.tsv", ("box",))
    bounds = ledger(source/"single-credit-cover.tsv", ("box",))
    check(len(bounds) == 97 and bounds.keys() == old.keys() == control.keys(), "wrong box panel")
    for k in old:
        check(all(old[k][v] == control[k][v] for v in ("A19", "low", "fixed", "upper")),
              "changed historical bound")
    plans = ledger(prior/"all/thresholds-schedules.tsv", ("box", "reorder"))
    inputs = json.loads((earlier/"anchors.json").read_text())
    pivots, peaks = [], {}
    needed = set()
    maps = {}
    for b in (3, 5):
        labels = json.loads((earlier/"oracle"/(str(b)+".json")).read_text())["stages"]
        maps[b] = labels
        rows, peaks[b] = junctions(inputs[str(b)], labels, b, plans[b, 1]["order"])
        pivots.extend(rows)
        for role in (0, 1):
            maximum = base = labels[0]["row"][3]
            prefix = 0
            for digit in plans[b, role]["order"]+"0":
                j = int(digit)
                needed.update((b, prefix, j, t) for t in range(base, maximum+1))
                if j:
                    prefix |= 1 << (j-1)
                    maximum += 2*len(labels[j-1]["remove"])
    evidence = [list(map(int, r.values())) for r in records(source/"single-credit-junctions.tsv")]
    check(pivots == evidence, "wrong orientation")
    fixed = ledger(source/"thresholds-paths.tsv", KEYS)
    old_paths = ledger(prior/"all/thresholds-paths.tsv", KEYS)
    check(fixed.keys() == needed and all(old_paths[k] == r for k, r in fixed.items()),
          "changed fixed-order transfer")
    paths = {arm: {} for arm in ARMS}
    for r in records(source/"single-credit-paths.tsv"):
        arm = r.pop("arm")
        key = tuple(int(r[q]) for q in KEYS)
        check(arm in paths and key not in paths[arm], "duplicate transfer")
        paths[arm][key] = r
    policies = {}
    for r in records(source/"single-credit-policies.tsv"):
        key = int(r["box"]), r["arm"]
        check(key not in policies, "duplicate policy")
        policies[key] = r
    check(len(policies) == 8, "missing policy")
    projected = {}
    all_plans = []
    for arm in ARMS:
        reference = prior/("d2-"+("direct" if arm == "native" else arm)+".tsv")
        independent = ledger(reference, KEYS)
        check(len(independent) == 78 and paths[arm] == independent, "changed signed transfer")
        for b in (3, 5):
            best = policies[b, arm]
            order = plans[b, 1]["order"]
            scores = enumerate_plans(b, order, paths[arm], maps[b])
            value, thresholds = scores[0]
            check(len(scores) == 243 and (value, thresholds, order, peaks[b][arm]) ==
                  (int(best["upper"]), best["high_thresholds"], best["order"], int(best["peak_sites"])),
                  "wrong high policy")
            check(int(best["work"]) > 0 and int(best["joins"]) > 0, "missing charged work")
            projected[arm,b] = value
            all_plans.extend([b, arm, order, h, v] for v, h in scores)
    for k in paths["native"]:
        for column in BINS:
            values = {a: int(paths[a][k][column]) for a in ARMS}
            for a in ("sites", "absent"):
                check(0 <= values["once"] <= values[a] <= values["native"], "inconsistent containment")
    totals = Counter()
    for (b,), r in bounds.items():
        native = int(old[b,]["upper"])
        expected = {a: min(native, projected.get((a,b), native)) for a in ARMS}
        check([int(r[q]) for q in ("A20", "sites", "absent", "once", "upper")] ==
              [*expected.values(), min(expected.values())], "wrong assembly")
        check(int(r["work"]) > 0 and bool(int(r["joins"])) == (b in maps), "unmetered work")
        if b in maps:
            additional = [policies[b, arm] for arm in ARMS[1:]]
            check(int(r["joins"]) == sum(int(p["joins"]) for p in additional) and
                  int(r["work"]) >= sum(int(p["work"]) for p in additional),
                  "incorrect metering")
        totals.update(expected)
    archive = {r["arm"]: int(r["all97"]) for r in records(PUBLICATION/"A20-B20/d2-ablations.tsv")}
    check(dict(totals) == archive, "changed A20 ablations")
    if write:
        table(run/"d2-plans.tsv", "box arm order high_thresholds upper", all_plans)
        print("verified", len(bounds), "box totals,", len(pivots), "junctions,", len(fixed), "control rows,",
              sum(map(len, paths.values())), "A20 Python transfers and", len(all_plans), "threshold policies")
        for k, v in totals.items():
            print(k, v)


def tamper(run, data):
    for suffix, key, reason in (("junctions", "feasible", "wrong orientation"),
                                ("paths", "tail", "changed signed transfer"),
                                ("policies", "high_thresholds", "wrong high policy"),
                                ("policies", "peak_sites", "wrong high policy"),
                                ("cover", "joins", "incorrect metering"),
                                ("cover", "upper", "wrong assembly")):
        with TemporaryDirectory() as name:
            path = Path(name)
            (path/"all").mkdir()
            for f in (run.resolve()/"all").glob("*.tsv"):
                dst = path/"all"/f.name
                if f.name != "single-credit-"+suffix+".tsv":
                    dst.symlink_to(f)
                    continue
                lines = f.read_text().splitlines()
                row = lines[1].split("\t")
                i = lines[0].split("\t").index(key)
                row[i] = str(int(row[i])+1)
                lines[1] = "\t".join(row)
                dst.write_text("\n".join(lines)+"\n")
            try:
                verify(path, data)
            except AssertionError as e:
                check(str(e) == reason, "unexpected rejection")
                print("rejected altered", suffix, key)
            else:
                raise AssertionError("accepted changed "+suffix)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--tamper", action="store_true")
    args = parser.parse_args()
    if args.tamper:
        tamper(args.run, args.data)
    else:
        verify(args.run, args.data, write=True)
