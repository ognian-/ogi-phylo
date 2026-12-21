#!/usr/bin/env python3
"""Check common A11 clades, named R21 resolutions and exact control optima.

python3 -B tests/topology_family/resumed_common.py R21_ARCHIVE A7_RUN A10_RUN A11_RUN OUT_DIR
[--case d2]

The input consists of the pinned, live A10 boxes. Use resumed.py and
the price replay separately to verify the sweep itself. This audit checks
the actual surviving language, including the resolutions of each literal
optimal witness. The conditional d10 incumbent is outside its ceiling.

In resumed-support.tsv, carried considers the unchanged families alone.
It limits what the chosen targets can possibly settle. Repriced, trials
and a11 describe all candidates after input prices, after intersecting
the tested exclusions, and after child prices, respectively. A variable
answer need not have optimal trees on both sides.

For each new universal decision, resumed-evidence.tsv traces each A10
box allowing the opposite answer. Trial rows identify the earliest
prefix attaining the final loss of those counterexamples. Each records
a nonempty rejected cell of the last test in that prefix, after all
previous cuts. The before/after counts refer to the whole test and are
repeated when multiple cells contribute. A conflict has no price fraction.
"""

import argparse
from collections import Counter, defaultdict
from fractions import Fraction
from pathlib import Path

from box_common import (SUPPORT as A10_SUPPORT, opposite, read_boxes, replacements,
                        stages, union, verify_row)
from campaign import table
from common import COMMON, base, confirm
from extension_witnesses import witness
from grammar import PUBLICATION
from implications import decide, family
from joint import read
from optimal import check
from pair_residual import count, survivors
from pairs import PRICE_FIELDS
from profiles import CASES, compare, prior_family
from propagate import CELLS
from questions import families
from resumed import SCHEDULE, TRIALS, VISITS, live, records
from target import number


SUPPORT = ("case site states binary tips a7 a8_joint a9 a10 carried repriced trials a11 "
           "witness_present mask")


def prices(folder, report):
    rejected, bounds = {}, {}
    for i, row in enumerate(records(folder / "best.tsv", PRICE_FIELDS), 1):
        check(row["target"] == str(report["ceiling"]) and row["rejected"] in ("0", "1"), "wrong price")
        rejected[i] = row["rejected"] == "1"
        if rejected[i]:
            bounds[i] = ("-", "-")
            if not row["packing"].startswith("!"):
                lower = max(Fraction(int(row[k + "_n"]), int(row[k + "_d"])) for k in ("direct", "packed"))
                check(lower > report["ceiling"], "reported price permits the target")
                bounds[i] = lower.numerator, lower.denominator
    check(len(rejected) == report["proofs"], "wrong number of proofs")
    if report["open"]:
        compare(report, dict(common_rejected=rejected[len(rejected)]), "common price")
        check(report["conditional"] or not report["common_rejected"], "rejected unconditional witness")
    return rejected, bounds


def replay(folder, case, panel, prior, report, rows, key, total, known, output):
    roots = {i: family(panel.n, row) for i, row in rows.items()}
    checks = defaultdict(list)
    rejected, bounds = prices(folder, report)
    boxes, groups = read_boxes(folder, case, panel, roots, key, known, rejected, checks)
    tried, cut = replacements(folder, panel, boxes, key, rejected)
    phases, terminals = stages(folder, panel, roots, boxes, groups, tried, cut, report)
    # The A10 stage reader labels its input "a9" and output "a10".
    # On a continuation there must be exactly one unmodified input per visit.
    check(phases["a9"] == phases["inherited"] and prior["residual"] == report["initial"],
          "changed input boxes")
    schedule = records(folder / "schedule.tsv", SCHEDULE)
    visits = records(folder / "visits.tsv", VISITS)
    carried = []
    for (i, source), item, visit in zip(rows.items(), schedule, visits, strict=True):
        compare(item, dict(box=str(i), seed=source["seed"], mode=visit["mode"]), "origin")
        compare(visit, dict(boxes="1", clauses="0", inherited=source["mass"]), "input visit")
        parent, = (b for b in groups[i] if not b.parent)
        check(parent.domain == roots[i], "different mask set in resumed box")
        if visit["mode"] == "carry" and not parent.rejected:
            check(not number(visit["parent"]) and visit["residual"] == source["mass"], "changed carry")
            carried.append(parent.domain)
    if known:
        check(known.score == report["ceiling"] and sum(b.winners for b in terminals) == known.total,
              "lost scored optima")
        compare(report, dict(score=known.score, trees=str(known.total)), "aggregate optimum")
        for tag, i, j, score, winners, named, mass in checks["controls"]:
            if not boxes[j].parent:
                compare(rows[i], dict(score=score, trees=str(winners)), "A10 control")
            output["controls"].append([tag, rows[i]["seed"], i, j, score, winners, named, mass])
    else:
        check("trees" not in report and "score" not in report, "unexpected aggregate score")
    if key:
        check(sum(b.named for b in terminals) == total, "lost a named witness resolution")
        matches = [b for b in terminals if b.domain[0] <= key and not b.domain[1] & key]
        check(len(matches) == 1 and matches[0].named, "lost displayed witness")
        match, = matches
        output["witnesses"].append([case, report["ceiling"], panel.n, len(key) - 1, total,
                                    rows[match.seed]["seed"], match.seed, match.id,
                                    sum(bool(b.named) for b in terminals), known.total if known else "-"])
    return roots, groups, carried, (phases["repriced"], phases["trials"], phases["a10"]), bounds


def support(case, panel, original, menu, old, folder, prior, report, roots, carried, phases,
            key, total, known, output):
    published = {int(r["mask"], 16): r for r in records(
        PUBLICATION / "A10-B10/box-support.tsv", A10_SUPPORT.split()) if r["case"] == case}
    before = records(old / "common.tsv", COMMON)
    after = records(folder / "common.tsv", COMMON)
    changes = []
    possible = Counter()
    a10, a11 = {}, {}
    inputs = list(roots.values())
    live_boxes = phases[-1]
    for q in menu:
        m = q.mask
        if decide(panel.n, [original], m) != "variable":
            continue
        row = published.pop(m)
        earlier = a10[m] = decide(panel.n, inputs, m)
        verify_row(before, q, earlier)
        present = str(int(m in key)) if key else "-"
        compare(row, dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                          tips=str(m.bit_count()), witness_present=present, a10=earlier), "published A10")
        unchanged = decide(panel.n, carried, m) if carried else "empty"
        labels = [decide(panel.n, d, m) if d else "empty" for d in phases]
        if earlier == "variable":
            possible[unchanged] += 1
        final = labels[-1]
        if live_boxes:
            verify_row(after, q, final)
            a11[m] = final
            check(all(a == "variable" or a == b for a, b in zip([earlier, *labels], labels)),
                  "lost a prior universal decision")
            if final != "variable":
                check(unchanged in ("empty", final), "contradicts an unchanged box")
                confirm(panel.n, live_boxes, m, final)
        values = [case, q.site, q.states, int(q.binary), m.bit_count(), row["a7"], row["a8_joint"],
                  row["a9"], earlier, unchanged, *labels, present, hex(m)]
        output["support"].append(values)
        if earlier == "variable" and final in ("required", "forbidden"):
            first = ("repriced", "trials", "a11")[labels.index(final)]
            changes.append((q, final, [*values, first]))
    check(not published and next(before, None) is None and next(after, None) is None, "foreign common menu")

    size, req, ban = union(panel, original, inputs, a10, prior, key, total, known)
    current_size = yes = no = variable = "-"
    if live_boxes:
        current_size, yes, no = union(panel, original, live_boxes, a11, report, key, total, known)
        check(current_size <= size, "common mass increased")
        variable = len(a11) - yes - no
    output["summary"].append([case, report["ceiling"], len(a10), req, ban,
                              possible["required"] if carried else "-", possible["forbidden"] if carried else "-",
                              sum(d == "required" for _, d, _ in changes), sum(d == "forbidden" for _, d, _ in changes),
                              yes, no, variable, len(inputs), len(live_boxes), original[2], size,
                              current_size, prior["residual"], report["residual"]])
    return changes


def failed(row):
    """Yield each nonempty rejected cell and its signed clade conjunction."""
    masks = [int(row[k], 16) for k in ("first_mask", "second_mask") if row[k] != "-"]
    for bit, cell in enumerate(CELLS):
        if number(row["rejected"]) >> bit & 1:
            yield cell, frozenset(m if sign == "y" else -m for m, sign in zip(masks, cell))


def last_cut(n, parent, question, decision, tests, target):
    """Find the first prefix achieving target, recounting only counterexamples."""
    need, ban, _ = parent.domain
    mask = {question.mask}
    need, ban = (need, ban | mask) if decision == "required" else (need | mask, ban)

    def remaining(k, include=()):
        a, b = need | {m for m in include if m > 0}, ban | {-m for m in include if m < 0}
        if not count(n, a, b):
            return 0
        # A rejected joint answer excludes one conjunction. Intersect
        # all complements at once so earlier losses cannot be counted twice.
        clauses = {frozenset(-m for m in facts) for r in tests[:k] for _, facts in failed(r)}
        return sum(mass for _, _, mass in survivors(n, a, b, clauses))

    low, high = 0, len(tests)
    check(high and remaining(high) == target, "new cuts do not explain opposite mass")
    while low + 1 < high:
        mid = (low + high) // 2
        if remaining(mid) == target:
            high = mid
        else:
            low = mid
    before = remaining(low)
    row = tests[low]
    contributed = [(cell, remaining(low, facts)) for cell, facts in failed(row)]
    check(before > target and sum(k for _, k in contributed) == before - target, "wrong final trial loss")
    return row, before, contributed


def evidence(case, folder, panel, rows, groups, changes, bounds, output):
    if not changes:
        return
    trials = defaultdict(list)
    for row in records(folder / "trials.tsv", TRIALS):
        if number(row["rejected"]):
            trials[number(row["parent"])].append(row)
    for q, decision, values in changes:
        seeds, inputs, opposed = set(), [], 0
        for i, source in rows.items():
            parent, = (b for b in groups[i] if not b.parent)
            mass = opposite(panel.n, parent.domain, q.mask, decision)
            if not mass:
                continue
            seeds.add(number(source["seed"]))
            inputs.append(i)
            opposed += mass
            prefix = [case, q.site, q.states, decision, source["seed"], i]
            after = 0
            for b in groups[i]:
                if not b.rejected:
                    continue
                amount = opposite(panel.n, b.domain, q.mask, decision)
                if amount:
                    after += amount
                    output["evidence"].append([*prefix, b.id, "child" if b.parent else "repriced",
                                               *(["-"] * 6), b.proof, *bounds[b.proof], amount, 0, amount])
            check(after <= mass, "repriced counterexamples exceed parent's total")
            if after == mass:
                continue
            row, before, cells = last_cut(panel.n, parent, q, decision, trials[parent.id], after)
            for cell, amount in cells:
                if amount:
                    proof = number(row[cell + "_proof"])
                    output["evidence"].append([*prefix, parent.id, "trial", row["test"],
                                               row["first_site"], row["first_states"], row["second_site"],
                                               row["second_states"], cell, proof, *bounds[proof], before,
                                               after, amount])
        check(opposed > 0, "decision was already universal")
        output["changes"].append([*values, ",".join(map(str, sorted(seeds))), ",".join(map(str, inputs)), opposed])


def audit(archive, a7, a10, a11, case, output):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    old, folder = a10 / name, a11 / name
    digest, rows = live(old)
    scored = case in ("d5", "d7", "d8")
    plan, panel, seeds, menu, _ = families(archive, a7, case, scored)
    expected = dict(source_sha256=plan["source_sha256"], ceiling=plan.get("conditional_upper", plan["upper"]),
                    conditional=case == "d10", partitioned=scored)
    prior = read(old / "disjoint.json")
    report = read(folder / "disjoint.json")
    compare(prior, dict(**expected, schema="larch3.disjoint.v1"), "A10 identity")
    compare(report, dict(**expected, schema="larch3.continuation.v1", premise_sha256=digest), "A11 identity")
    for row in rows.values():
        original, excluded, _ = family(panel.n, seeds[number(row["seed"])])
        need, ban, _ = family(panel.n, row)
        check(original <= need and excluded <= ban, "A10 box lost its original A7 constraints")
    key, total = set(), 0
    if not report["conditional"]:
        _, _, key, _, total, _ = witness(archive, a7 / name, case)
    known = prior_family(case, plan)
    roots, groups, carried, phases, bounds = replay(
        folder, case, panel, prior, report, rows, key, total, known, output)
    changes = support(case, panel, base(a7 / name, panel), menu, old, folder, prior, report,
                      roots, carried, phases, key, total, known, output)
    evidence(case, folder, panel, rows, groups, changes, bounds, output)
    print(f"{case} inputs={len(roots)} open={len(phases[-1])} new_decisions={len(changes)}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "a7", "a10", "a11", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--case", choices=CASES)
    args = parser.parse_args()
    output = defaultdict(list)
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.a10, args.a11, case, output)
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / "resumed-summary.tsv", "case ceiling eligible a10_required a10_forbidden "
          "possible_required possible_forbidden new_required new_forbidden a11_required a11_forbidden "
          "variable a10_open a11_open original_mass a10_common_mass a11_common_mass a10_residual "
          "a11_residual", output["summary"])
    table(args.output / "resumed-support.tsv", SUPPORT, output["support"])
    table(args.output / "resumed-changes.tsv", SUPPORT + " first_decided opposite_a7_seeds "
          "opposite_a10_boxes opposite_before", output["changes"])
    table(args.output / "resumed-evidence.tsv", "case site states decision a7_seed a10_box a11_box "
          "mechanism test first_site first_states second_site second_states cell proof numerator denominator "
          "before after contribution", output["evidence"])
    table(args.output / "resumed-witnesses.tsv", "case score tips proper_clades refinements a7_seed "
          "a10_box a11_box retained_boxes prior_optima", output["witnesses"])
    table(args.output / "resumed-controls.tsv", "case a7_seed a10_box a11_box score minimizers "
          "witness_refinements mass", output["controls"])


if __name__ == "__main__":
    main()
