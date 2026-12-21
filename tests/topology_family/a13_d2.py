"""Replay d2 probe choices and measure chart size after recursive splitting.

python3 -B tests/topology_family/a13_d2.py R21_ARCHIVE A12_RUN REPORT_DIR [--run A13_RUN]

Without --run, compute ranks using only A12. With --run, use the audited
full sweep as a fixed menu of responses. Subsets of its probes enforce
only the recorded rejected cells. Neither simulated trial budgets nor
the chart diagnostic include the benefit of repricing replacement boxes.
Also record next-round ranks on A13 boxes, using only other A7 seeds.
"""

import argparse
from collections import Counter, defaultdict
from fractions import Fraction
from functools import cache
from pathlib import Path

from a6_report import records
from a9_report import ratio
from boxes import Box, cell_counts, probes, ranked
from campaign import check, data, table
from continued import live, source
from implications import family
from independent import dataset
from pair_residual import count, survivors
from projections import Panel
from propagate import CELLS
from questions import Question
from resumed import terminals
from resumed_common import failed


FOCUS = (38, 41, 42)
NEXT = (99, 109, 107)
TIER = {(433, 4), (1075, 8), (226, 1)}
CAPS = {"tests": (1, 2, 4, 8, 16, 32, 64, 128),
        "work": (100000000, 250000000, 500000000, 900000000, 1800000000)}


def signed(a, b, answer):
    """Canonical key for a concrete two-mask assignment in either order."""
    return frozenset(x if s == "y" else -x for x, s in zip((a, b), answer, strict=True))


def history(plan, roots, focus):
    """Estimate rejection rates using pairs from other A7 seeds in the given round."""
    schedule = {int(r["box"]): int(r["seed"]) for r in records(plan / "schedule.tsv")}
    owners = {r["id"]: schedule[int(r["seed"])] for r in records(plan / "boxes.tsv")}
    held = {int(roots[i]["seed"]) for i in focus}
    seen = Counter()
    rejected = Counter()
    for r in records(plan / "trials.tsv"):
        if owners[r["parent"]] in held:
            continue
        x, y = (int(r[k + "_mask"], 16) for k in ("first", "second"))
        for bit, name in enumerate(CELLS):
            if int(r[name + "_mass"]):
                key = signed(x, y, name)
                seen[key] += 1
                rejected[key] += int(r["rejected"]) >> bit & 1
    return {key: Fraction(rejected[key], v) for key, v in seen.items()}


def orders(panel, root, menu, rates):
    """All rankings use the original balanced enumeration as final tie break."""
    choices = ranked(panel.n, menu, root)
    forecast = {}
    masses = {}
    by_label = {}
    for a, b in probes(choices, "pair"):
        pair = x, y = a[0].mask, b[0].mask
        by_label[pair] = ((a[0].site, a[0].states), (b[0].site, b[0].states))
        sizes = cell_counts(panel.n, root, a, b)
        check(min(sizes) >= 0 and sum(sizes) == root.mass, "wrong d2 cell partition")
        masses[pair] = sizes
        forecast[pair] = sum(v * rates.get(signed(x, y, c), 0)
                             for c, v in zip(CELLS, sizes, strict=True))
    rules = {
        "balanced": list(masses),
        "targeted": sorted(masses, key=lambda p: TIER.isdisjoint(by_label[p])),
        "one": sorted(masses, key=lambda p: (433, 4) not in by_label[p]),
        "both": sorted(masses, key=lambda p: -len(TIER.intersection(by_label[p]))),
        "history": sorted(masses, key=lambda p: -forecast[p]),
    }
    return rules, by_label, masses, forecast


def questions(prior):
    return [Question(int(r["site"]), int(r["states"]), int(r["mask"], 16), bool(int(r["binary"])))
            for r in records(prior / "common.tsv")]


def domains(panel, prior):
    """Rank hypotheses before reading any current trials."""
    pin, roots = live(prior, a13=True)
    rates = history(prior, roots, FOCUS)
    menu = questions(prior)
    tasks, report = {}, []
    for i in FOCUS:
        row = roots[i]
        root = Box(i, *family(panel.n, row), int(row["max_cells"]), False)
        rules, labels, masses, forecast = orders(panel, root, menu, rates)
        ranks = {k: {p: j for j, p in enumerate(v, 1)} for k, v in rules.items()}
        for p, score in forecast.items():
            r = [index[p] for index in ranks.values()]
            a, b = labels[p]
            report.append([i, row["seed"], *a, *b, *r, ratio(score.numerator, score.denominator * root.mass)])
        tasks[i] = root, rules, masses
    return pin, tasks, menu, report


def prospective(panel, plan, roots):
    """Forecast at the next count leaders, with no later outcomes available."""
    seeds = {row["box"]: row["seed"] for row in records(plan / "schedule.tsv")}
    origins = {i: dict(row, seed=seeds[row["seed"]]) for i, row in roots.items()}
    leaders = sorted(roots, key=lambda i: -int(roots[i]["mass"]))[:len(NEXT)]
    check(tuple(leaders) == NEXT, "unexpected d2 leaders")
    rates = history(plan, origins, NEXT)
    menu = questions(plan)
    for i in NEXT:
        row = origins[i]
        root = Box(i, *family(panel.n, row), int(row["max_cells"]), False)
        rules, labels, masses, forecast = orders(panel, root, menu, rates)
        balanced = {p: j for j, p in enumerate(rules["balanced"], 1)}
        by_mass = sorted(masses, key=lambda p: -max(masses[p]))
        mass = {p: j for j, p in enumerate(by_mass, 1)}
        for j, p in enumerate(rules["history"], 1):
            score = forecast[p]
            a, b = labels[p]
            yield [i, row["seed"], *a, *b, balanced[p], mass[p], j,
                   ratio(score.numerator, score.denominator * root.mass)]


def responses(folder, tasks, pin):
    result = data(folder / "disjoint.json")
    check(result["premise_sha256"] == pin and result["ceiling"] == 493, "wrong d2 parent")
    parents = {r["parent"]: int(r["seed"]) for r in records(folder / "visits.tsv") if r["mode"] == "pair"}
    by_parent = defaultdict(dict)
    for r in records(folder / "trials.tsv"):
        i = parents.get(r["parent"])
        if i not in tasks:
            continue
        pair = tuple(int(r[k + "_mask"], 16) for k in ("first", "second"))
        check(pair not in by_parent[i] and pair in tasks[i][2], "foreign or repeated pair")
        check(tuple(int(r[c + "_mass"]) for c in CELLS) == tasks[i][2][pair], "wrong cell mass")
        by_parent[i][pair] = r
    check(set(by_parent) == set(FOCUS), "missing d2 probes")
    return by_parent


def prefix_curves(n, root, orders, reference):
    """Charge only reported trial work. Include completed tests at each cap."""
    check(list(reference) == orders["balanced"], "need exhaustive balanced reference")
    for policy, keys in orders.items():
        clauses = set()
        retained = root.mass
        cumulative = [0]
        for key in keys:
            cumulative.append(cumulative[-1] + int(reference[key]["work"]))
        checkpoints = set(CAPS["tests"]) | {len(keys)}
        for cap in CAPS["work"]:
            checkpoints.add(max(i for i, work in enumerate(cumulative) if work <= cap))
        points = [(0, 0, retained)]
        for index, key in enumerate(keys, 1):
            row = reference[key]
            if int(row["rejected"]):
                clauses.update(frozenset(-m for m in facts) for _, facts in failed(row))
            if index not in checkpoints:
                continue
            left = sum(size for _, _, size in survivors(n, root.need, root.ban, clauses))
            check(0 <= left <= retained, "prefix count increased")
            retained = left
            points.append((index, cumulative[index], retained))
        yield policy, points


def curves(run, n, tasks, pin, initial):
    full = responses(run / "plan-d2", tasks, pin)
    for name, order in (("sample", "balanced"), ("targeted", "targeted"), ("one", "one")):
        for i, data_by_key in responses(run / name / "plan-d2", tasks, pin).items():
            check(list(data_by_key) == tasks[i][1][order][:len(data_by_key)], "different native prefix")
            for k, row in data_by_key.items():
                check(row["rejected"] == full[i][k]["rejected"], "order changed a rejection")
    rows = []
    combined = defaultdict(list)
    for i, (root, rules, masses) in tasks.items():
        # Post-hoc control for the preference for very large answer sets.
        # Keep the earlier, frozen rank file unchanged.
        rules = dict(rules, mass=sorted(masses, key=lambda p: -max(masses[p])))
        final = set()
        for policy, points in prefix_curves(n, root, rules, full[i]):
            final.add(points[-1][2])
            for unit, cutoffs in CAPS.items():
                for cap in cutoffs:
                    column = 1 if unit == "work" else 0
                    point = max(p for p in points if p[column] <= cap)
                    combined[unit, cap, policy].append((*point, root.mass))
                    rows.append([i, unit, cap, policy, *point, ratio(point[2], root.mass)])
        check(len(final) == 1, "full probes depend on order")
    for (unit, cap, policy), values in combined.items():
        tests, work, residual, selected = map(sum, zip(*values, strict=True))
        kept = initial - selected + residual
        rows.append(["selected", unit, cap, policy, tests, work, residual, ratio(residual, selected)])
        rows.append(["panel", unit, cap, policy, tests, work, kept, ratio(kept, initial)])
    return rows


def minimax(panel, menu, current, exhaustive=True):
    """Exact minimax on all pre-existing questions, with no price pruning.

    Every internal node chooses a clade with two feasible answers. Both
    children are obligatory. Stopping now is an available option.
    """
    need, ban, mass = family(panel.n, current)
    root = Box(int(current["id"]), need, ban, mass, int(current["max_cells"]), False)
    check(panel.profile(need, ban).max_cells == root.cells, "wrong initial chart")
    eligible = ranked(panel.n, menu, root)
    # If some trees answer no to every question in the root menu, they
    # follow an all-no path in any adaptive split tree. At fixed required
    # masks another ban can only refine the child classes. Their product
    # of (multiplicity + 1) is therefore monotone along this path.
    lower = mass - sum(present for _, present in eligible)
    check(lower > 0, "cannot certify a nonempty all-no path by union bound")
    low = [mass, lower, ratio(lower, mass)]
    if not exhaustive:
        return [root.index, len(eligible), "-", root.cells, root.cells, "-", "-", *low, "-", "-"]
    choices = [q for q, _ in eligible]
    check(len(choices) <= 8, "too many chart choices for an exhaustive audit")
    negative = count(panel.n, need, ban | {q.mask for q in choices})
    check(lower <= negative <= mass, "all-no count below union bound")
    seen = []

    @cache
    def visit(yes, no):
        a = need | {q.mask for j, q in enumerate(choices) if yes >> j & 1}
        b = ban | {q.mask for j, q in enumerate(choices) if no >> j & 1}
        size = count(panel.n, a, b)
        check(size > 0, "infeasible partial assignment")
        chart = panel.profile(a, b).max_cells
        best = chart
        for j, q in enumerate(choices):
            bit = 1 << j
            if (yes | no) & bit:
                continue
            left = count(panel.n, a | {q.mask}, b)
            if not 0 < left < size:
                continue
            y, yc = visit(yes | bit, no)
            x, xc = visit(yes, no | bit)
            check(left == y and x + y == size, "bad recursive chart split")
            best = min(best, max(yc, xc))
        seen.append((chart, best))
        return size, best

    checked, optimum = visit(0, 0)
    check(checked == mass and optimum == root.cells, "minimax disagrees with all-no path")
    return [root.index, len(choices), len(seen), root.cells, optimum,
            min(s[0] for s in seen), max(s[0] for s in seen), *low, negative, ratio(negative, mass)]


def obstruction(archive, prior, panel, menu, roots, run):
    d2 = source(prior, "d2", a13=True)
    pin, seed = live(d2, a13=True)
    old = seed[64]
    fresh = [r for r in roots.values() if r["seed"] == "64"]
    check(len(fresh) == 1, "unexpected survivors of d2 box 64")
    short, chain = (run / name / "plan-d2" for name in ("short", "chain"))
    for folder in (short, chain):
        check(data(folder / "disjoint.json")["premise_sha256"] == pin, "wrong d2 chain input")
    compact = [r for r in terminals(short).values() if r["seed"] == "64"]
    check(len(compact) == 1 and family(panel.n, compact[0]) == family(panel.n, fresh[0]),
          "d2 short chain differs from exhaustive pairs")
    need, ban, mass = family(panel.n, old)
    root = Box(64, need, ban, mass, int(old["max_cells"]), False)
    absent = ban | {q.mask for q, _ in ranked(panel.n, menu, root)}
    tail = [r for r in records(chain / "boxes.tsv")
            if r["seed"] == "64" and family(panel.n, r)[:2] == (need, absent)]
    check(len(tail) == 1 and tail[0]["rejected"] == "1"
          and int(tail[0]["mass"]) == count(panel.n, need, absent), "wrong d2 chain tail")
    yield ["d2", "A12", *minimax(panel, menu, old)]
    yield ["d2", "A13", *minimax(panel, menu, fresh[0])]
    d10 = source(prior, "d10", a13=True)
    w = archive / "candidate/panels/public/cold/d10/solution/witness.pb"
    prior63 = live(d10, a13=True)[1][63]
    yield ["d10", "A12", *minimax(Panel(dataset(w, d10)[1]), questions(d10), prior63, False)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--run", type=Path)
    a = parser.parse_args()
    prior = source(a.prior, "d2", a13=True)
    witness = a.archive / "candidate/panels/validation/cold/d2/solution/witness.pb"
    panel = Panel(dataset(witness, prior)[1])
    pin, tasks, menu, forecast = domains(panel, prior)
    a.out.mkdir(parents=True, exist_ok=True)
    table(a.out / "d2-forecast.tsv", "a12_box seed site_a states_a site_b states_b balanced targeted one "
          "both history predicted_fraction", forecast)
    if a.run:
        initial = int(data(prior / "disjoint.json")["residual"])
        table(a.out / "d2-prefix.tsv", "a12_box unit cap_per_box policy tests work retained fraction",
              curves(a.run, panel.n, tasks, pin, initial))
        roots = terminals(a.run / "plan-d2")
        table(a.out / "d2-next.tsv", "a13_box seed site_a states_a site_b states_b balanced mass history "
              "predicted_fraction", prospective(panel, a.run / "plan-d2", roots))
        table(a.out / "d2-minimax.tsv", "case generation box questions nodes initial optimal min_seen max_seen "
              "mass no_lower no_fraction_lower no_exact no_fraction_exact",
              obstruction(a.archive, a.prior, panel, menu, roots, a.run))


if __name__ == "__main__":
    main()
