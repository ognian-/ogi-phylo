#!/usr/bin/env python3
"""Verify common clades and optimal trees through the A10 partitions.

python3 -B tests/topology_family/box_common.py R21_ARCHIVE A7_RUN A9_RUN A10_RUN OUT_DIR
[--case d2]

The original family has the A7 hierarchy and joint binary decisions.
For each two-sided question, trace its status across A9, the inherited
boxes, their repricing, the new cuts, and the final child prices. Variable
means that both answers have candidate trees. The common mass applies
only the universal answers to the original family.

For a new decision, box-evidence.tsv traces boxes admitting the opposite
answer. A partner appears if every nonempty opposite cell failed its
price. Different partners can independently prove the same exclusion.
Their counts overlap. A dash in the price fields indicates a conflict or
a decision requiring the combined cuts rather than a single trial.

Use boxes.py and the independent pricing replay to justify the complete
partition and bound receipts. Here all terminal counts, the opposite
answers of universal clades, and every named resolution of the original
optimal witnesses are checked separately. D10 is conditional at 628 and
its incumbent is outside that ceiling.
"""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from fractions import Fraction
from itertools import combinations
from pathlib import Path

from boxes import BOXES, TRIALS, VISITS, pin
from campaign import table
from common import COMMON, base, confirm, terminals
from extension_witnesses import intersection, optimum, witness
from grammar import PUBLICATION
from implications import decide, family
from intersections import residual
from joint import read
from optimal import check
from pairs import PRICE_FIELDS, crosses
from profiles import CASES, compare, prior_family, winner_count
from propagate import CELLS, ROUNDS, records
from questions import families
from target import number


STAGES = ("a9", "inherited", "repriced", "trials", "a10")
SUPPORT = ("case site states binary tips original a7 a8_joint " + " ".join(STAGES)
           + " witness_present mask")


@dataclass
class Box:
    id: int
    seed: int
    parent: int
    proof: int
    domain: tuple
    rejected: bool
    named: int
    winners: int


def separate(n, siblings):
    """Siblings are disjoint before any subsequent pricing."""
    for left, right in combinations(siblings, 2):
        a, b, _ = left.domain
        c, d, _ = right.domain
        if a & d or c & b or any(crosses(x, y) for x in a - c for y in c - a):
            continue
        check(not residual(n, a | c, b | d), f"overlap between boxes {left.id} and {right.id}")


def read_boxes(folder, case, panel, roots, key, known, prices, output):
    boxes = {}
    groups = defaultdict(list)
    for i, row in enumerate(records(folder / "boxes.tsv", BOXES), 1):
        seed, parent, proof = (number(row[k]) for k in ("seed", "parent", "proof"))
        check(row["id"] == str(i) and seed in roots and row["rejected"] in ("0", "1"), "unknown box")
        rejected = row["rejected"] == "1"
        check(prices.get(proof) == rejected, f"price mismatch at box {i}")
        if parent:
            check(parent in boxes and boxes[parent].seed == seed and not boxes[parent].parent
                  and not boxes[parent].rejected, "invalid parent")
        original, excluded, size = boxes[parent].domain if parent else roots[seed]
        need, ban, mass = domain = family(panel.n, row)
        check(original <= need and excluded <= ban and 0 < mass <= size, "box drifted outside its parent")
        check(residual(panel.n, need, ban) == mass, f"wrong box count {i}")
        named = intersection(panel.n, key, need, ban) if key else 0
        check(named <= mass and not (rejected and named), f"excluded witness resolutions at box {i}")

        winners = 0
        if known:
            winners = winner_count(known, need - {panel.full}, ban)
            check(named <= winners <= mass and not (rejected and winners), f"lost optimum at box {i}")
            compare(row, dict(score=str(known.score) if winners else "-", trees=str(winners)), "control")
            # D7 and d8 fit an uncapped joint response chart. D5 uses
            # the disjoint A3 clade classes checked by prior_family.
            if known.keys is not None:
                score, count = optimum(panel, need, ban)
                check(score >= known.score and (count if score == known.score else 0) == winners,
                      "uncapped chart disagrees with prior optimal DAG")
            output["controls"].append([case, seed, i, row["score"], winners, named, mass])
        else:
            compare(row, dict(score="-", trees="-"), "unscored box")
        boxes[i] = Box(i, seed, parent, proof, domain, rejected, named, winners)
        groups[seed].append(boxes[i])
    return boxes, groups


def replacements(folder, panel, boxes, key, prices):
    """A rejected conjunction removes its parent even if no child remains."""
    tried = Counter()
    cut = set()
    for trial in records(folder / "trials.tsv", TRIALS):
        parent = number(trial["parent"])
        check(parent in boxes and not boxes[parent].parent and not boxes[parent].rejected, "invalid trial")
        tried[parent] += 1
        flags = number(trial["rejected"])
        check(flags < 16 and number(trial["test"]) == tried[parent], "invalid trial record")
        if flags:
            cut.add(parent)
        need, ban, mass = boxes[parent].domain
        questions = [int(trial[k], 16) for k in ("first_mask", "second_mask") if trial[k] != "-"]
        total = named = 0
        for bit, cell in enumerate(CELLS):
            size = int(trial[cell + "_mass"])
            proof = number(trial[cell + "_proof"])
            reject = bool(flags >> bit & 1)
            if not size:
                check(not proof and not reject, "priced empty cell")
                continue
            check(size > 0 and prices.get(proof) == reject, "invalid cell price")
            total += size
            if boxes[parent].named:
                yes = {m for m, s in zip(questions, cell) if s == "y"}
                no = set(questions) - yes
                amount = intersection(panel.n, key, need | yes, ban | no)
                check(amount <= size and not (amount and reject), "trial removed witness resolutions")
                named += amount
        check(total == mass and named == boxes[parent].named, "trial did not preserve coverage")
    return tried, cut


def stages(folder, panel, roots, boxes, groups, tried, cut, report):
    phases = {name: [] for name in STAGES}
    phases["a9"] = list(roots.values())
    live, targets = [], set()
    visits = records(folder / "visits.tsv", VISITS)
    for (seed, (_, _, initial)), row in zip(roots.items(), visits, strict=True):
        parent = number(row["parent"])
        inherited = [b for b in groups[seed] if not b.parent]
        children = [b for b in groups[seed] if b.parent]
        separate(panel.n, inherited)
        separate(panel.n, children)
        check(all(parent == b.parent for b in children), "children of another parent")
        if parent:
            check(parent in boxes and boxes[parent] in inherited and not boxes[parent].rejected,
                  "missing trial parent")
            targets.add(parent)
        replaced = parent in cut or (row["mode"] == "split" and tried[parent] > 0)
        check(not children or replaced, "children without a replacement")
        survivors = [b for b in inherited if not b.rejected]
        final = [b for b in survivors if not (replaced and b.id == parent)] + children
        kept = [b for b in final if not b.rejected]
        prior_size = sum(b.domain[2] for b in inherited)
        kept_size = sum(b.domain[2] for b in kept)
        check(kept_size <= prior_size <= initial, "unaccounted seed mass")
        compare(row, dict(seed=str(seed), initial=str(initial), boxes=str(len(inherited)),
                          inherited=str(prior_size), tests=str(tried[parent]), final=str(len(children)),
                          open=str(len(kept)), residual=str(kept_size)), "visit")
        for stage, batch in zip(STAGES[1:], (inherited, survivors, final, kept), strict=True):
            phases[stage].extend(b.domain for b in batch)
        live.extend(kept)
    check(tried.keys() <= targets, "unexpected trial parent")
    compare(report, dict(roots=len(roots), boxes=len(boxes), open=len(live),
                         initial=str(sum(f[2] for f in phases["a9"])),
                         inherited=str(sum(f[2] for f in phases["inherited"])),
                         residual=str(sum(f[2] for f in phases["a10"]))), "disjoint counts")
    return phases, live


def verify_row(stream, q, label):
    compare(next(stream, {}), dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                                   mask=f"{q.mask:x}", required=str(int(label == "required")),
                                   forbidden=str(int(label == "forbidden"))), "common clade")


def union(panel, original, domains, labels, report, key, total, known):
    """Reimpose all universal answers at once on the original hierarchy."""
    need, ban, mass = original
    yes = {m for m, x in labels.items() if x == "required"}
    no = {m for m, x in labels.items() if x == "forbidden"}
    need, ban = need | yes, ban | no
    size = residual(panel.n, need, ban)
    check(sum(d[2] for d in domains) <= size <= mass, "impossible common mass")
    compare(report, dict(common_mass=str(size), common_required=len(yes), common_forbidden=len(no)),
            "common hierarchy")
    if key:
        check(intersection(panel.n, key, need, ban) == total, "common hierarchy lost named trees")
    if known:
        check(winner_count(known, need - {panel.full}, ban) == known.total, "common hierarchy lost winners")
    return size, len(yes), len(no)


def opposite(n, domain, mask, decision):
    """Count surviving counterexamples to a newly universal answer."""
    need, ban, mass = domain
    if decision == "required":
        return 0 if mask in need else residual(n, need, ban | {mask})
    if mask in ban or any(crosses(mask, x) for x in need):
        return 0
    return mass if mask in need else residual(n, need | {mask}, ban)


def evidence(case, n, folder, roots, boxes, bounds, changes, output):
    """Identify every single trial sufficient to exclude a counterexample."""
    if not changes:
        return
    trials = defaultdict(list)
    for row in records(folder / "trials.tsv", TRIALS):
        if number(row["rejected"]):
            trials[number(row["parent"])].append(row)

    def listing(ids):
        return ",".join(map(str, ids)) or "-"

    for q, decision, values in changes:
        old = [i for i, d in roots.items() if opposite(n, d, q.mask, decision)]
        inherited, repriced = [], []
        token = f"{q.mask:x}"
        for box in boxes.values():
            if box.parent:
                continue
            mass = opposite(n, box.domain, q.mask, decision)
            if not mass:
                continue
            inherited.append(box.id)
            prefix = [case, q.site, q.states, decision, box.seed, box.id]
            if box.rejected:
                output["evidence"].append([*prefix, "repriced", "-", "-", "-", "-", box.proof,
                                           *bounds[box.proof], mass])
                continue
            repriced.append(box.id)
            supported = False
            for row in trials[box.id]:
                keys = [row["first_mask"], row["second_mask"]]
                if token not in keys:
                    continue
                index = keys.index(token)
                answer = "n" if decision == "required" else "y"
                cells = [c for c in CELLS if c[index] == answer and row[c + "_mass"] != "0"]
                check(sum(int(row[c + "_mass"]) for c in cells) == mass, "opposite cells lost mass")
                if not all(number(row["rejected"]) >> CELLS.index(c) & 1 for c in cells):
                    continue
                supported = True
                other = "first" if index else "second"
                for c in cells:
                    proof = number(row[c + "_proof"])
                    output["evidence"].append([*prefix, "trial", row["test"], row[other + "_site"],
                                               row[other + "_states"], c, proof, *bounds[proof], mass])
            if not supported:
                output["evidence"].append([*prefix, "combined", *(["-"] * 7), mass])
        output["changes"].append([*values, listing(old), listing(inherited), listing(repriced)])


def support(case, panel, menu, original, old, current, phases, key, total, known, prior, report, output):
    published = {int(r["mask"], 16): r for r in records(PUBLICATION / "A9-B9/common-support.tsv")
                 if r["case"] == case}
    before = records(old / "common.tsv", COMMON)
    after = records(current / "common.tsv", COMMON)
    a9, a10 = {}, {}
    changes = []
    for q in menu:
        mask = q.mask
        if decide(panel.n, [original], mask) != "variable":
            continue
        prior_row = published.pop(mask)
        labels = [decide(panel.n, phases[s], mask) if phases[s] else "empty" for s in STAGES]
        compare(prior_row, dict(site=str(q.site), states=str(q.states), binary=str(int(q.binary)),
                                tips=str(mask.bit_count()), a9=labels[0]), "published A9 status")
        verify_row(before, q, labels[0])
        a9[mask] = labels[0]
        if phases["a10"]:
            verify_row(after, q, labels[-1])
            a10[mask] = labels[-1]
            check(all(a == "variable" or a == b for a, b in zip(labels, labels[1:])),
                  "lost a common decision during refinement")
            if labels[-1] != "variable":
                confirm(panel.n, phases["a10"], mask, labels[-1])
        values = [case, q.site, q.states, int(q.binary), mask.bit_count(), "variable",
                  prior_row["a7"], prior_row["joint"], *labels, int(mask in key) if key else "-", hex(mask)]
        output["support"].append(values)
        if labels[0] == "variable" and labels[-1] in ("required", "forbidden"):
            first = next(s for s, label in zip(STAGES, labels) if label != "variable")
            changes.append((q, labels[-1], [*values, first]))
    check(not published and next(before, None) is None and next(after, None) is None, "foreign common menu")

    size, req, ban = union(panel, original, phases["a9"], a9, prior, key, total, known)
    current_size = 0
    new_req = new_ban = "-"
    if phases["a10"]:
        current_size, yes, no = union(panel, original, phases["a10"], a10, report, key, total, known)
        check(current_size <= size, "common mass increased")
        new_req, new_ban = yes - req, no - ban
    output["summary"].append([case, report["ceiling"], len(a9), req, ban, new_req, new_ban,
                              *[sum(label == state for label in a10.values())
                                for state in ("required", "forbidden", "variable")],
                              len(phases["a9"]), len(phases["a10"]), original[2], size,
                              current_size if phases["a10"] else "-", prior["residual"],
                              report["inherited"], report["residual"]])
    print(f"{case} live={len(phases['a10'])} eligible={len(a9)} "
          f"new_required={new_req} new_forbidden={new_ban}", flush=True)
    return changes


def audit(archive, a7, a9, a10, case, output):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    old, folder = a9 / name, a10 / name
    scored = case in ("d5", "d7", "d8")
    plan, panel, seeds, menu, premise = families(archive, a7, case, scored)
    expected = dict(source_sha256=plan["source_sha256"], ceiling=plan.get("conditional_upper", plan["upper"]),
                    conditional=case == "d10", partitioned=scored)
    prior = read(old / "propagation.json")
    report = read(folder / "disjoint.json")
    compare(prior, dict(**expected, premise_sha256=premise), "A9")
    compare(report, dict(**expected, schema="larch3.disjoint.v1", premise_sha256=pin(old)), "A10")

    known = prior_family(case, plan)
    key, total = set(), 0
    if not report["conditional"]:
        _, _, key, parts, total, ua = witness(archive, a7 / name, case)
    old_live, displayed = terminals(old, panel, seeds, prior, known, key, total)
    roots = {number(row["seed"]): family(panel.n, row) for row in records(old / "rounds.tsv", ROUNDS)
             if row["status"] in ("fixed", "carried")}
    check(list(roots.values()) == old_live, "wrong A9 seeds")

    prices, bounds = {}, {}
    for i, row in enumerate(records(folder / "best.tsv", PRICE_FIELDS), 1):
        check(row["target"] == str(report["ceiling"]) and row["rejected"] in ("0", "1"), "wrong price")
        prices[i] = row["rejected"] == "1"
        if prices[i]:
            bounds[i] = ("-", "-")
            if not row["packing"].startswith("!"):
                best = max(Fraction(int(row[k + "_n"]), int(row[k + "_d"])) for k in ("direct", "packed"))
                check(best > report["ceiling"], "reported price permits the target")
                bounds[i] = best.numerator, best.denominator
    check(len(prices) == report["proofs"], "wrong proof count")
    boxes, groups = read_boxes(folder, case, panel, roots, key, known, prices, output)
    tried, cut = replacements(folder, panel, boxes, key, prices)
    phases, live = stages(folder, panel, roots, boxes, groups, tried, cut, report)
    if live:
        compare(report, dict(common_rejected=prices[len(prices)]), "common proof")
        check(report["conditional"] or not report["common_rejected"], "rejected unconditional source")
    if known:
        check(sum(b.winners for b in live) == known.total, "lost scored optima")
        compare(report, dict(score=known.score, trees=str(known.total)), "scored controls")
    else:
        check("trees" not in report and "score" not in report, "unexpected scored aggregate")
    if key:
        check(sum(b.named for b in live) == total, "lost witness resolutions")
        matches = [b for b in live if b.domain[0] <= key and not b.domain[1] & key]
        check(len(matches) == 1 and matches[0].named, "lost displayed witness")
        seed, serial, _ = displayed[0]
        check(matches[0].seed == seed, "witness changed seed")
        output["witnesses"].append([case, plan["upper"], ua, len(parts) - 1, total, seed, serial,
                                    matches[0].id, sum(bool(b.named) for b in live),
                                    known.total if known else "-"])
    changes = support(case, panel, menu, base(a7 / name, panel), old, folder, phases,
                      key, total, known, prior, report, output)
    evidence(case, panel.n, folder, roots, boxes, bounds, changes, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "a7", "a9", "a10", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--case", choices=CASES)
    args = parser.parse_args()
    output = defaultdict(list)
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.a9, args.a10, case, output)
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / "box-summary.tsv", "case ceiling eligible a9_required a9_forbidden "
          "new_required new_forbidden a10_required a10_forbidden variable a9_open a10_open original_mass "
          "a9_common_mass a10_common_mass a9_residual inherited residual", output["summary"])
    table(args.output / "box-support.tsv", SUPPORT, output["support"])
    table(args.output / "box-changes.tsv", SUPPORT + " first_decided a9_opposite_seeds "
          "inherited_opposite_boxes repriced_opposite_boxes", output["changes"])
    table(args.output / "box-evidence.tsv", "case site states decision seed box mechanism test "
          "partner_site partner_states cell proof numerator denominator opposite_in_box", output["evidence"])
    table(args.output / "box-witnesses.tsv", "case score ua proper_clades refinements seed a9_round "
          "a10_box retained_boxes prior_optima", output["witnesses"])
    table(args.output / "box-controls.tsv", "case seed box score minimizers witness_refinements mass",
          output["controls"])


if __name__ == "__main__":
    main()
