#!/usr/bin/env python3
"""Check A11 or A12 common clades, named R21 resolutions and exact control optima.

python3 -B tests/topology_family/resumed_common.py R21_ARCHIVE A7_RUN A10_RUN A11_RUN OUT_DIR
[--case d2]
python3 -B tests/topology_family/resumed_common.py R21_ARCHIVE A7_RUN A11_RUN A12_RUN OUT_DIR
--continued [--case d2]

Use resumed.py or continued.py and the price replay separately to verify
the sweep itself. This audit checks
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

With --continued the prefix becomes continued-, and the input is the A11
full policy on d2, early on d10 and main elsewhere. In counterexamples.tsv
each proposed universal answer to a previously variable question is paired
with the boxes admitting the opposite answer and their exact opposing mass.
The carried IDs refer to untouched A11 inputs. A box can appear on both sides.
"""

import argparse
from collections import Counter, defaultdict
from fractions import Fraction
from math import prod
from pathlib import Path

from box_common import (SUPPORT as A10_SUPPORT, opposite, read_boxes, replacements,
                        stages, union, verify_row)
from campaign import table
from common import COMMON, base, confirm
from extension_witnesses import witness
from grammar import PUBLICATION
from implications import decide, family
from independent import hierarchy
from intersections import remaining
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
CONTINUED_SUPPORT = ("case site states binary tips a7 a8_joint a9 a10 a11 carried repriced trials a12 "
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
    carried = {}
    for (i, source), item, visit in zip(rows.items(), schedule, visits, strict=True):
        compare(item, dict(box=str(i), seed=source["seed"], mode=visit["mode"]), "origin")
        compare(visit, dict(boxes="1", clauses="0", inherited=source["mass"]), "input visit")
        parent, = (b for b in groups[i] if not b.parent)
        check(parent.domain == roots[i], "different mask set in resumed box")
        if visit["mode"] == "carry" and not parent.rejected:
            check(not number(visit["parent"]) and visit["residual"] == source["mass"], "changed carry")
            carried[i] = parent.domain
    if known:
        check(known.score == report["ceiling"] and sum(b.winners for b in terminals) == known.total,
              "lost scored optima")
        compare(report, dict(score=known.score, trees=str(known.total)), "aggregate optimum")
        for tag, i, j, score, winners, named, mass in checks["controls"]:
            if not boxes[j].parent:
                compare(rows[i], dict(score=score, trees=str(winners)), "input control")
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
    return roots, groups, carried, (phases["repriced"], phases["trials"], phases["a10"]), bounds, terminals


def history(case, policy):
    """Reconstruct the exact input policy. A11 support.tsv alone describes main."""
    published = {int(r["mask"], 16): r for r in records(
        PUBLICATION / "A10-B10/box-support.tsv", A10_SUPPORT.split()) if r["case"] == case}
    if policy:
        for item in published.values():
            item["a11"] = item["a10"]
        fields = ("policy " + SUPPORT + " first_decided opposite_a7_seeds opposite_a10_boxes opposite_before")
        for row in records(PUBLICATION / "A11-B11/changes.tsv", fields.split()):
            if row["case"] == case and row["policy"] == policy:
                item = published[int(row["mask"], 16)]
                compare(item, dict(site=row["site"], states=row["states"], a10="variable",
                                   a11="variable"), "new A11 decision")
                check(row["a11"] in ("required", "forbidden"), "unexpected A11 decision")
                item["a11"] = row["a11"]
    return published


def support(case, panel, original, menu, old, folder, prior, report, roots, carried, phases,
            key, total, known, output, policy):
    published = history(case, policy)
    before = records(old / "common.tsv", COMMON)
    after = records(folder / "common.tsv", COMMON)
    changes = []
    possible = Counter()
    previous, current = {}, {}
    inputs = list(roots.values())
    live_boxes = phases[-1]
    for q in menu:
        m = q.mask
        if decide(panel.n, [original], m) != "variable":
            continue
        row = published.pop(m)
        earlier = previous[m] = decide(panel.n, inputs, m)
        verify_row(before, q, earlier)
        present = str(int(m in key)) if key else "-"
        compare(row, dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                          tips=str(m.bit_count()), witness_present=present), "published question")
        check(row["a11" if policy else "a10"] == earlier, "changed input decision")
        unchanged = decide(panel.n, carried.values(), m) if carried else "empty"
        labels = [decide(panel.n, d, m) if d else "empty" for d in phases]
        if earlier == "variable":
            possible[unchanged] += 1
        final = labels[-1]
        if live_boxes:
            verify_row(after, q, final)
            current[m] = final
            check(all(a == "variable" or a == b for a, b in zip([earlier, *labels], labels)),
                  "lost a prior universal decision")
            if final != "variable":
                check(unchanged in ("empty", final), "contradicts an unchanged box")
                confirm(panel.n, live_boxes, m, final)
        values = [case, q.site, q.states, int(q.binary), m.bit_count(), row["a7"], row["a8_joint"],
                  row["a9"], row["a10"]]
        if policy:
            values.append(earlier)
        values.extend([unchanged, *labels, present, hex(m)])
        output["support"].append(values)
        if earlier == "variable" and final in ("required", "forbidden"):
            first = ("repriced", "trials", "a12" if policy else "a11")[labels.index(final)]
            changes.append((q, final, [*values, first]))
    check(not published and next(before, None) is None and next(after, None) is None, "foreign common menu")

    size, req, ban = union(panel, original, inputs, previous, prior, key, total, known)
    current_size = yes = no = variable = "-"
    if live_boxes:
        current_size, yes, no = union(panel, original, live_boxes, current, report, key, total, known)
        check(current_size <= size, "common mass increased")
        variable = len(current) - yes - no
    output["summary"].append([case, report["ceiling"], len(previous), req, ban,
                              possible["required"] if carried else "-", possible["forbidden"] if carried else "-",
                              sum(d == "required" for _, d, _ in changes), sum(d == "forbidden" for _, d, _ in changes),
                              yes, no, variable, len(inputs), len(live_boxes), original[2], size,
                              current_size, prior["residual"], report["residual"]])
    return changes, [(q, current.get(q.mask, "empty")) for q in menu if previous.get(q.mask) == "variable"]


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


def marginals(n, domain, questions):
    """Count trees displaying each mask using one factorization per box.

    An optional clade is a union of siblings. Forbidding this union only
    changes the count at their joint parent. Multiply by all other factors
    to count the complement, then subtract from the verified box mass.
    """
    need, ban, mass = domain
    parts = hierarchy(n, sorted(need))

    def project(mask):
        root = min(x for x in need if x & mask == mask)
        children = [x for x in parts[root] if x & mask]
        if sum(children) != mask:
            return root, 0
        return root, sum(x & -x for x in children)

    bans = defaultdict(set)
    for mask in ban:
        root, units = project(mask)
        if units:
            bans[root].add(units)
    factors = {x: remaining(len(ch), frozenset(bans[x])) for x, ch in parts.items()}
    check(prod(factors.values()) == mass > 0, "wrong local factors")
    for q, _ in questions:
        if q.mask in need:
            yield mass
            continue
        root, units = project(q.mask)
        if not units or units in bans[root]:
            yield 0
            continue
        free = remaining(len(parts[root]), frozenset(bans[root] | {units}))
        check(0 <= free <= factors[root], "invalid optional clade count")
        yield mass - free * (mass // factors[root])


def counterexamples(case, n, questions, roots, carried, terminals, output):
    """For both directions, trace the remaining opposite resolutions per A11 input."""
    initial = {i: list(marginals(n, domain, questions)) for i, domain in roots.items()}
    kept = {b.id: list(marginals(n, b.domain, questions)) if b.parent else initial[b.seed]
            for b in terminals}

    def listing(ids):
        return ",".join(map(str, ids)) or "-"

    for j, (q, final) in enumerate(questions):
        for label in ("required", "forbidden"):
            def opposed(mass, yes):
                return mass - yes if label == "required" else yes

            old = {i: opposed(domain[2], initial[i][j]) for i, domain in roots.items()}
            new = {b.id: opposed(b.domain[2], kept[b.id][j]) for b in terminals}
            before = [i for i in old if old[i]]
            unchanged = [i for i in before if i in carried]
            after = [i for i in new if new[i]]
            pending = Counter()
            for b in terminals:
                pending[b.seed] += new[b.id]
            check(all(pending[i] <= amount for i, amount in old.items()), "new counterexamples")
            check(before and bool(after) == (final not in (label, "empty")), "wrong clade status")
            output["counterexamples"].append([
                case, q.site, q.states, label, final, len(before), len(unchanged), len(after),
                sum(old.values()), sum(old[i] for i in unchanged), sum(new.values()),
                listing(before), listing(unchanged), listing(after)])


def audit(archive, a7, previous, current, case, output, continued=False):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    folder = current / name
    if continued:
        from continued import live as continued_live, source
        old = source(previous, case)
        digest, rows = continued_live(old)
        policy = "main" if old.parent == previous else old.parent.name
    else:
        old = previous / name
        digest, rows = live(old)
        policy = None
    scored = case in ("d5", "d7", "d8")
    plan, panel, seeds, menu, _ = families(archive, a7, case, scored)
    expected = dict(source_sha256=plan["source_sha256"], ceiling=plan.get("conditional_upper", plan["upper"]),
                    conditional=case == "d10", partitioned=scored)
    prior = read(old / "disjoint.json")
    report = read(folder / "disjoint.json")
    before = "larch3.continuation.v1" if continued else "larch3.disjoint.v1"
    after = "larch3.continuation.v2" if continued else "larch3.continuation.v1"
    compare(prior, dict(**expected, schema=before), "input identity")
    compare(report, dict(**expected, schema=after, premise_sha256=digest), "output identity")
    for row in rows.values():
        original, excluded, _ = family(panel.n, seeds[number(row["seed"])])
        need, ban, _ = family(panel.n, row)
        check(original <= need and excluded <= ban, "input box lost its original A7 constraints")
    key, total = set(), 0
    if not report["conditional"]:
        _, _, key, _, total, _ = witness(archive, a7 / name, case)
    known = prior_family(case, plan)
    roots, groups, carried, phases, bounds, terminals = replay(
        folder, case, panel, prior, report, rows, key, total, known, output)
    changes, variable = support(case, panel, base(a7 / name, panel), menu, old, folder, prior, report,
                               roots, carried, phases, key, total, known, output, policy)
    evidence(case, folder, panel, rows, groups, changes, bounds, output)
    if continued:
        counterexamples(case, panel.n, variable, roots, carried, terminals, output)
    print(f"{case} inputs={len(roots)} open={len(phases[-1])} new_decisions={len(changes)}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "a7", "previous", "current", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--continued", action="store_true", help="check the A11 to A12 continuation")
    args = parser.parse_args()
    output = defaultdict(list)
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.previous, args.current, case, output, args.continued)
    args.output.mkdir(parents=True, exist_ok=True)
    prefix, old, new = ("continued", "a11", "a12") if args.continued else ("resumed", "a10", "a11")

    def write(name, fields):
        table(args.output / f"{prefix}-{name}.tsv", fields, output[name])

    labels = CONTINUED_SUPPORT if args.continued else SUPPORT
    write("summary", f"case ceiling eligible {old}_required {old}_forbidden "
          f"possible_required possible_forbidden new_required new_forbidden {new}_required {new}_forbidden "
          f"variable {old}_open {new}_open original_mass {old}_common_mass {new}_common_mass "
          f"{old}_residual {new}_residual")
    write("support", labels)
    write("changes", labels + f" first_decided opposite_a7_seeds opposite_{old}_boxes opposite_before")
    write("evidence", f"case site states decision a7_seed {old}_box {new}_box "
          "mechanism test first_site first_states second_site second_states cell proof numerator denominator "
          "before after contribution")
    write("witnesses", f"case score tips proper_clades refinements a7_seed {old}_box {new}_box "
          "retained_boxes prior_optima")
    write("controls", f"case a7_seed {old}_box {new}_box score minimizers witness_refinements mass")
    if args.continued:
        write("counterexamples", "case site states proposal a12 a11_boxes carried_boxes a12_boxes "
              "a11_mass carried_mass a12_mass a11_ids carried_ids a12_ids")


if __name__ == "__main__":
    main()
