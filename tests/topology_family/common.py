#!/usr/bin/env python3
"""Verify universal A9 clade decisions and the retained optimal witnesses.

python3 -B tests/topology_family/common.py R21_ARCHIVE A7_RUN A8_RUN A9_RUN OUT_DIR

Rebuild the original question menu and the A8 support labels by tip mask.
For every universal conclusion, require the opposite answer to have zero
binary resolutions at every surviving terminal. A variable label describes
the surviving candidates and makes no claim that both answers are optimal.
In common-summary.tsv the retained columns count the decisions first made
by the A8 joint intersections relative to A7. The new and lost columns
compare A9 with those intersections. The common mass applies just the
universal answers to the original hierarchy and binary decisions.

On the five unconditional cases, track all named binary resolutions of
the R21 literal trees. For d5/d7/d8 intersect every terminal with the prior
complete optimum. Use propagate.py and best.py separately to replay the
deductions and their prices.
"""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from math import prod
from pathlib import Path

from campaign import table
from extension_witnesses import intersection, witness
from grammar import PUBLICATION
from implications import decide, family
from intersections import residual
from joint import read
from lineage import count
from optimal import check
from pairs import PRICE_FIELDS, crosses, residual as recursive_count
from profiles import CASES, compare, prior_family, winner_count
from propagate import ROUNDS, records
from questions import FAMILIES, QUESTIONS, families
from target import number


COMMON = "site states binary mask required forbidden".split()
SUPPORT = "case site states binary tips a7 repriced priced joint mask".split()
STAGES = ("a7", "repriced", "priced", "joint")


def pin(folder, benchmark, names):
    hashes = {}
    for line in (PUBLICATION / f"benchmark-{benchmark}.sha256").read_text().splitlines():
        digest, name = line.split()
        hashes[name] = digest
    for name in names:
        key = f"{folder.name}/{name}"
        check(sha256((folder / name).read_bytes()).hexdigest() == hashes[key], f"foreign {key}")


def base(folder, panel):
    """Include the joint binary decisions beyond the compulsory hierarchy."""
    pin(folder, "a7-b7", ("hierarchy.tsv", "binary.tsv", "profiles.tsv"))
    need = {int(row.split()[1], 16) for row in (folder / "hierarchy.tsv").read_text().splitlines()}
    ban = set()
    for line in (folder / "binary.tsv").read_text().splitlines():
        status, site, word = line.split()
        mask = int(word, 16)
        check(status in ("required", "forbidden") and panel.binary[number(site)] == mask,
              "unknown binary decision")
        (need if status == "required" else ban).add(mask)
    mass = residual(panel.n, need, ban)
    check(mass > 0 and mass == prod(int(r["residual"]) for r in records(folder / "profiles.tsv")),
          "original hierarchy count differs")
    return need, ban, mass


def historical(folder, n, seeds, digest):
    """Reconstruct A8 joint intersections, keeping each A7 seed separate."""
    pin(folder, "a8-b8", ("extension.json", "families.tsv", "questions.tsv"))
    report = read(folder / "extension.json")
    compare(report, dict(premise_sha256=digest, roots=len(seeds)), "A8 premises")
    groups = {stage: [] for stage in STAGES}
    groups["a7"] = [family(n, r) for r in seeds.values() if r["status"] == "open"]
    cuts = defaultdict(list)
    for row in records(folder / "questions.tsv", QUESTIONS):
        cuts[number(row["seed"])].append(row)
    for row in records(folder / "families.tsv", FAMILIES):
        if row["status"] == "open":
            groups["priced"].append(family(n, row))
        if row["parent"] != "0" or row["rejected"] == "1":
            continue
        need, ban, mass = family(n, row)
        groups["repriced"].append((need, ban, mass))
        questions = cuts[number(row["seed"])]
        yes = {int(q["mask"], 16) for q in questions if q["no_rejected"] == "1"}
        no = {int(q["mask"], 16) for q in questions if q["yes_rejected"] == "1"}
        left = count(n, need | yes, ban | no) if yes or no else mass
        if left:
            groups["joint"].append((need | yes, ban | no, left))
    check(sum(m for _, _, m in groups["priced"]) == int(report["residual"]), "A8 live count")
    return groups


def terminals(folder, panel, seeds, report, optimum, key, total):
    """Count only the final segment of each disjoint A7 seed."""
    live, displayed = [], []
    n, full = panel.n, panel.full
    completed = set()
    retained = winners = 0
    serial = 0
    for serial, row in enumerate(records(folder / "rounds.tsv", ROUNDS), 1):
        seed = number(row["seed"])
        check(row["round"] == str(serial) and seed in seeds and seed not in completed, "invalid round")
        if row["status"] == "reduce":
            continue
        completed.add(seed)
        active = row["status"] in ("carried", "fixed")
        check(active or row["status"] in ("rejected", "closed"), "unknown terminal")
        check(row["rejected"] == str(int(row["status"] == "rejected")), "incorrect terminal flag")
        need, ban, mass = family(n, row)
        original, banned, _ = family(n, seeds[seed])
        check(original <= need and banned <= ban, "terminal dropped inherited constraints")
        check(mass > 0 and residual(n, need, ban) == mass, "wrong terminal count")
        check(row["kept"] == str(mass if active else 0), "wrong retained count")
        if active:
            live.append((need, ban, mass))

        named = 0
        if key:
            named = intersection(n, key, need, ban)
            check(named <= mass and (active or not named), "excluded a named witness resolution")
            if need <= key and not ban & key:
                check(active and named, "lost the literal witness")
                displayed.append((seed, serial, row["status"]))
            retained += named
        if optimum:
            count_here = winner_count(optimum, need - {full}, ban)
            check(named <= count_here <= mass and (active or not count_here), "lost a known optimum")
            compare(row, dict(score=str(optimum.score) if count_here else "-", trees=str(count_here)),
                    "terminal optimum")
            winners += count_here
        else:
            compare(row, dict(score="-", trees="-"), "unscored terminal")

    check(completed == seeds.keys(), "missing terminal")
    compare(report, dict(rounds=serial, open=len(live), excluded=len(seeds) - len(live),
                         residual=str(sum(m for _, _, m in live))), "A9 coverage")
    if optimum:
        check(winners == optimum.total and optimum.score == report["ceiling"], "incomplete optimum")
        compare(report, dict(score=optimum.score, trees=str(winners)), "overall score")
    else:
        check("score" not in report and "trees" not in report, "unexpected aggregate score")
    if key:
        check(len(displayed) == 1 and retained == total, "witness coverage differs")
    return live, displayed


def confirm(n, domains, mask, label):
    """Independently count opposite answers by recursion on the largest ban."""
    for need, ban, _ in domains:
        if label == "required":
            check(mask in need or not recursive_count(n, need, ban | {mask}), "optional clade")
        elif label == "forbidden":
            if mask not in ban and not any(crosses(mask, x) for x in need):
                check(not recursive_count(n, need | {mask}, ban), "possible clade")


def labels(case, n, menu, original, groups):
    published = {}
    for row in records(PUBLICATION / "A8-B8/support.tsv", SUPPORT):
        if row["case"] == case:
            mask = int(row["mask"], 16)
            check(mask not in published, "duplicate A8 mask")
            published[mask] = row
    if case in ("d2", "d6", "d10"):
        check(published.keys() == {q.mask for q in menu}, "different A8 menu")

    eligible = []
    for q in menu:
        history = {stage: decide(n, rows, q.mask) for stage, rows in groups.items()}
        if published:
            compare(published[q.mask], dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                                            tips=str(q.mask.bit_count()), **history), "A8 support")
        initial = decide(n, [original], q.mask)
        if initial == "variable":
            eligible.append((q, history))
        else:
            check(all(v == initial for v in history.values()), "lost a base decision")
    return eligible


def audit(archive, prior, previous, current, case, output):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    folder = current / name
    report = read(folder / "propagation.json")
    scored = case in ("d5", "d7", "d8")
    plan, panel, seeds, menu, digest = families(archive, prior, case, scored)
    ceiling = plan.get("conditional_upper", plan["upper"])
    compare(report, dict(schema="larch3.propagation.v1", source_sha256=plan["source_sha256"],
                         premise_sha256=digest, ceiling=ceiling, conditional=case == "d10",
                         roots=len(seeds), partitioned=scored), "A9 premises")
    key, total = set(), 0
    if not report["conditional"]:
        _, _, key, parts, total, ua = witness(archive, prior / name, case)
    optimum = prior_family(case, plan)
    live, displayed = terminals(folder, panel, seeds, report, optimum, key, total)
    if displayed:
        output["witnesses"].append([case, ceiling, ua, len(parts) - 1, total, *displayed[0],
                                    optimum.total if optimum else "-"])

    original = base(prior / name, panel)
    groups = historical(previous / name, panel.n, seeds, digest)
    eligible = labels(case, panel.n, menu, original, groups)
    rows = records(folder / "common.tsv", COMMON)
    changes = Counter()
    required, forbidden = set(), set()
    for q, history in (eligible if live else ()):
        row = next(rows, None)
        check(row is not None, "missing common decision")
        mask = q.mask
        label = decide(panel.n, live, mask)
        compare(row, dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                          mask=f"{mask:x}", required=str(int(label == "required")),
                          forbidden=str(int(label == "forbidden"))), "common decision")
        if label != "variable":
            confirm(panel.n, live, mask, label)
            (required if label == "required" else forbidden).add(mask)
            if key:
                check((mask in key) == (label == "required"), "contradicts literal witness")
        if history["a7"] != history["joint"]:
            check(history["a7"] == "variable" and label == history["joint"], "lost an A8 decision")
            changes["retained", label] += 1
        if history["joint"] != label:
            changes["new" if history["joint"] == "variable" else "lost"] += 1
        output["support"].append([case, q.site, q.states, int(q.binary), mask.bit_count(),
                                  *(history[k] for k in STAGES), label, int(mask in key) if key else "-",
                                  hex(mask)])
    check(next(rows, None) is None, "surplus common decision")
    if case == "d2":
        check((changes["retained", "required"], changes["retained", "forbidden"]) == (2, 17),
              "expected 19 new d2 decisions from the A8 intersection")

    mass = 0
    if live:
        need, ban, initial_mass = original
        need, ban = need | required, ban | forbidden
        mass = residual(panel.n, need, ban)
        check(int(report["residual"]) <= mass <= initial_mass, "impossible common mass")
        if key:
            check(intersection(panel.n, key, need, ban) == total, "common clades lost witness resolutions")
        if optimum:
            check(winner_count(optimum, need - {panel.full}, ban) == optimum.total,
                  "common clades lost a known optimum")
        compare(report, dict(common_mass=str(mass), common_required=len(required),
                             common_forbidden=len(forbidden)), "common hierarchy")
        check(type(report["common_rejected"]) is bool and
              (report["conditional"] or not report["common_rejected"]), "rejected unconditional witness")
        check(type(report["common_work"]) is int and report["common_work"] > 0, "missing common work")
        last = None
        for i, last in enumerate(records(folder / "best.tsv", PRICE_FIELDS), 1):
            check(last["target"] == str(ceiling), "wrong pricing ceiling")
        check(last and i == report["proofs"], "missing common proof")
        compare(last, dict(rejected=str(int(report["common_rejected"]))), "common price")
    else:
        check(not any(k.startswith("common_") for k in report), "vacuous common conclusion")
    size = len(eligible) if live else 0
    counts = [size, len(required), len(forbidden), size - len(required) - len(forbidden)]
    output["summary"].append([case, ceiling, len(live), *counts, changes["retained", "required"],
                              changes["retained", "forbidden"], changes["new"], changes["lost"], mass])
    print(f"{case} open={len(live)} eligible={size} required={len(required)} forbidden={len(forbidden)} "
          f"new_since_A8={changes['new']} lost={changes['lost']}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "prior", "previous", "current", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--case", choices=CASES)
    args = parser.parse_args()
    output = defaultdict(list)
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.prior, args.previous, args.current, case, output)
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / "common-support.tsv", "case site states binary tips a7 repriced priced joint a9 "
          "witness_present mask", output["support"])
    table(args.output / "common-summary.tsv", "case ceiling open eligible required forbidden variable "
          "retained_required retained_forbidden new_since_a8 lost_since_a8 common_mass", output["summary"])
    table(args.output / "common-witnesses.tsv",
          "case score ua proper_clades refinements seed round status prior_optima", output["witnesses"])


if __name__ == "__main__":
    main()
