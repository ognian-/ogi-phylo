#!/usr/bin/env python3
"""Compare A10 d10 probe policies and follow the archived A4 searches.

python3 -B tests/topology_family/box_tracking.py A4_RUN A7_RUN A9_RUN A10_RUN OUT_DIR

Use boxes.py and the price replay to check the native receipts. D10 has
one inherited box per live A9 seed. This comparison uses that disjointness
to combine the main sweep with either or both sets of bounded probes.
The arms test different seeds. Their efficiencies describe this run only.

Work is the sum of recorded trial work. Gain in bits is log2(before/after)
on the entire remaining d10 panel. For this ratio use the count immediately
after combining probe exclusions, before pricing the replacement boxes.
The full terminal counts also include that last price. The trials from A4
are scored on literal trees, including polytomies. Labels test displayed
clades. Candidate counts are binary refinements, conditional on target 628.

The opportunities table covers the three largest boxes by mass and the
three widest by chart size, breaking ties by box ID. Its question maximizes
the smaller branch mass, breaking ties by site and state bits. A question
may already have been tested. The table measures balance only.

closures.tsv lists the first individual trial rejecting every nonempty
cell of its parent. The suffix work includes only the later trials on
that parent. This diagnoses the recorded sequence and does not estimate
runtime or detect earlier conflicts between several trials.
"""

import argparse
from collections import defaultdict
from dataclasses import dataclass
from decimal import Decimal, localcontext
from math import comb
from pathlib import Path

from boxes import BOXES, TRIALS, VISITS, pin, records
from campaign import data, table
from followthrough import observations, tally
from independent import dataset
from lineage import Family, count, overlaps
from optimal import check
from profiles import compare, masks
from projections import Panel
from questions import menu
from tracking import history, holds, shared


ARMS = {"single": (80, 150, 256), "limited": (154, 158), "pair": (84, 176)}
MAIN = set(ARMS["single"])
ALL = set().union(*ARMS.values())


@dataclass
class Box:
    id: int
    seed: int
    parent: int
    family: Family
    cells: int
    proof: int


@dataclass
class Visit:
    mode: str
    question_count: int
    tests: int
    work: int
    stopped: int
    initial: Box
    candidates: list
    final: list

    def baseline(self):
        return [] if self.initial.family.rejected else [self.initial]


def mass(boxes):
    return sum(b.family.size for b in boxes)


def load(panel, prior, folder, report):
    by_seed, probes = defaultdict(list), defaultdict(list)
    for i, r in enumerate(records(folder / "boxes.tsv", BOXES), 1):
        need = masks(r["required"], panel.n) | {panel.full}
        ban = masks(r["forbidden"], panel.n)
        f = Family(need, ban, int(r["mass"]), bool(int(r["rejected"])))
        seed = int(r["seed"])
        check(int(r["id"]) == i and seed in prior, "wrong box or seed")
        by_seed[seed].append(Box(i, seed, int(r["parent"]), f, int(r["max_cells"]), int(r["proof"])))
    for r in records(folder / "trials.tsv", TRIALS):
        probes[int(r["parent"])].append(r)

    visits = {}
    for r in records(folder / "visits.tsv", VISITS):
        i = int(r["seed"])
        root, *children = by_seed.pop(i)
        mode = next((k for k in ARMS if i in ARMS[k]), "carry")
        check(not root.parent and all(x.parent == root.id for x in children)
              and int(r["boxes"]) == 1 and not int(r["clauses"]) and r["mode"] == mode,
              "expected one A9 d10 hierarchy per seed")
        check(prior[i].size == root.family.size == int(r["initial"]) == int(r["inherited"])
              and root.family.need == prior[i].need and root.family.ban == prior[i].ban, "changed A9 family")
        parent = root.id if mode != "carry" and not root.family.rejected else 0
        tests = probes.pop(root.id, [])
        work = sum(int(t["work"]) for t in tests)
        check(parent == int(r["parent"]) and work == int(r["work"]) and len(tests) == int(r["tests"])
              and len(children) == int(r["final"]), "unexpected trial ledger")
        # A nonempty rejection can eliminate the entire parent, in which
        # case no child is emitted. A tested parent without cuts survives.
        replaced = any(int(t["rejected"]) for t in tests)
        check(not children or replaced, "children without a new exclusion")
        candidates = children if replaced or root.family.rejected else [root]
        final = [b for b in candidates if not b.family.rejected]
        check(mass(candidates) <= prior[i].size and len(final) == int(r["open"])
              and mass(final) == int(r["residual"]), "wrong retained family")
        visits[i] = Visit(mode, int(r["questions"]), len(tests), work, int(r["stopped"]), root, candidates, final)
    check(not probes and not by_seed and visits.keys() == prior.keys(), "incomplete A10 ledger")
    live = [b for v in visits.values() for b in v.final]
    compare(report, dict(roots=len(visits), open=len(live), initial=str(sum(f.size for f in prior.values())),
                         residual=str(mass(live)), max_cells=str(max((b.cells for b in live), default=0))),
            "A10 summary")
    return visits


def control_overlap(n, prior, control, visits, output):
    """Intersect the actual A10 terminal boxes with the separate A7 control."""
    matrix = overlaps(n, prior, control)
    rows, inside = [], {}
    for i, v in visits.items():
        parts = {j: matrix[i, j] for j in control if (i, j) in matrix}
        check(sum(parts.values()) == prior[i].size, "missing control mass")
        inside[v.initial.id] = sum(x for j, x in parts.items() if not control[j].rejected)
        for b in v.final:
            sizes = parts if not b.parent else {j: shared(n, b.family, control[j]) for j in parts}
            check(sum(sizes.values()) == b.family.size, "incomplete terminal intersection")
            inside[b.id] = sum(x for j, x in sizes.items() if not control[j].rejected)
            for j, x in sizes.items():
                if x:
                    rows.append([i, b.id, j, int(control[j].rejected), x])
    table(output / "intersections.tsv", "seed box control_node control_rejected intersection", rows)
    return inside


def closures(folder, visits, output):
    """Find direct complete exclusions without summing overlapping cuts."""
    parents = {v.initial.id: v for v in visits.values()}
    prefix, closed, rows = defaultdict(int), set(), []
    cells = ("yy", "yn", "ny", "nn")
    for r in records(folder / "trials.tsv", TRIALS):
        parent = int(r["parent"])
        if parent in closed:
            continue
        prefix[parent] += int(r["work"])
        v = parents[parent]
        sizes = [int(r[k + "_mass"]) for k in cells]
        proofs = [int(r[k + "_proof"]) for k in cells]
        check(sum(sizes) == v.initial.family.size and
              all(bool(size) == bool(proof) for size, proof in zip(sizes, proofs, strict=True)),
              "incomplete trial partition")
        live = sum(1 << j for j, size in enumerate(sizes) if size)
        if int(r["rejected"]) != live:
            continue
        check(not v.candidates, "parent survives a complete exclusion")
        closed.add(parent)
        test = int(r["test"])
        rows.append([v.initial.seed, v.mode, parent, test, r["first_site"], r["first_states"],
                     r["second_site"], r["second_states"], *proofs, v.tests, prefix[parent], v.work,
                     v.tests - test, v.work - prefix[parent]])
    table(output / "closures.tsv", "seed mode parent test first_site first_states second_site second_states "
          "yy_proof yn_proof ny_proof nn_proof tests prefix_work trial_work suffix_tests suffix_work", rows)
    print("Direct closures", len(rows), "later trials", sum(r[-2] for r in rows),
          "later trial work", sum(r[-1] for r in rows))


def observations_by_box(visits, trials, output):
    hits, labels = defaultdict(list), []
    for t in trials:
        head = [t[k] for k in ("case", "seed", "mode", "phase", "score", "control", "control_status",
                               "a7", "a7_status")]
        tail = [""] * 5
        if t["a7_status"] == "open":
            v = visits.get(t["a7"])
            entered = bool(v and v.initial.family.need <= t["present"]
                           and v.initial.family.ban.isdisjoint(t["present"]))
            tail[0] = int(entered)
            if entered:
                hits[v.initial.id].append(t)
                matches = [b for b in v.final if holds(t, b.family)]
                check(len(matches) <= 1, "overlapping A10 labels")
                if matches and matches[0].parent:
                    hits[matches[0].id].append(t)
                tail[1:] = [v.initial.id, v.mode, matches[0].id if matches else "", int(bool(matches))]
        labels.append([*head, *tail, t["sha256"]])
    table(output / "trials.tsv", "case seed mode phase score control_node control_status a7_node a7_status "
          "a9_open inherited_box visit_mode a10_box a10_open sha256", labels)
    return hits


def gain(before, after, work):
    """Keep small relative losses visible even when the ratio rounds to one."""
    if not after or not work:
        return "-", "-"
    if before == after:
        return "0", "0"
    with localcontext() as ctx:
        ctx.prec = len(str(before)) + 20
        bits = (Decimal(before) / after).ln() / Decimal(2).ln()
        return f"{bits:.12g}", f"{bits * 10**9 / work:.12g}"


def compare_arms(visits, hits, inside, output):
    def boxes(active):
        return [b for i, v in visits.items() for b in (v.final if i in active else v.baseline())]

    def summary(label, active):
        current = [v.initial for v in visits.values()] if active is None else boxes(active)
        total = mass(current)
        common = sum(inside[b.id] for b in current)
        width = max((b.cells for b in current), default=0)
        largest = max((b.family.size for b in current), default=0)
        seen = tally([t for b in current for t in hits[b.id]])
        print(label, "fraction of A9", total / original, "outside control", (total - common) / total if total else "-",
              "starts/outcomes/629", seen)
        return [label, len(current), total, common, total - common, largest, width, *seen]

    original = mass([v.initial for v in visits.values()])
    policies = [("a9", None), ("repriced", set()), ("main", MAIN),
                ("main_limited", MAIN | set(ARMS["limited"])),
                ("main_pair", MAIN | set(ARMS["pair"])), ("all", ALL)]
    table(output / "stages.tsv", "stage boxes mass control_open control_rejected largest_box max_cells "
          "starts outcomes at629", [summary(label, active) for label, active in policies])

    def efficiency(mode, seeds, base):
        group = [visits[i] for i in seeds]
        before = mass(boxes(base))
        target = sum(mass(v.baseline()) for v in group)
        probed = sum(mass(v.candidates) for v in group)
        final = sum(mass(v.final) for v in group)
        work = sum(v.work for v in group)
        available = sum(comb(v.question_count, 2) if v.mode == "pair" else v.question_count for v in group)
        bits, rate = gain(before, before - target + probed, work)
        print(mode, seeds, "trial work", work, "panel bits per billion", rate,
              "local share excluded by probes", (target - probed) / target if target else "-")
        return [mode, ",".join(map(str, seeds)), "main" if base else "repriced", available,
                sum(v.tests for v in group), sum(v.stopped for v in group), work,
                target, probed, final, before, before - target + probed,
                before - target + final, bits, rate]

    rows = []
    for mode, seeds in ARMS.items():
        base = set() if mode == "single" else MAIN
        rows.extend(efficiency(mode, [i], base) for i in seeds)
        rows.append(efficiency(mode, seeds, base))
    rows.append(efficiency("all", sorted(ALL), set()))
    table(output / "efficiency.tsv", "mode seeds baseline available tests stopped trial_work target_initial target_probed "
          "target_final panel_initial panel_probed panel_final probe_bits probe_bits_per_billion", rows)


def leaders(panel, source, folder, visits, hits, inside, output):
    """Rank terminal boxes. Profile a balanced question for large remaining boxes."""
    prices = {int(r["proof"]): r for r in records(folder / "variants.tsv")}
    live = [b for v in visits.values() for b in v.final]
    order = sorted(live, key=lambda b: (-b.family.size, b.id))
    width = sorted(live, key=lambda b: (-b.cells, b.id))
    ranks = {b.id: i for i, b in enumerate(width, 1)}
    print("Leading (seed, box) by mass", [(b.seed, b.id) for b in order[:5]],
          "by chart", [(b.seed, b.id) for b in width[:5]])
    choices = menu(source, panel)
    rows, opportunities = [], []
    for rank, b in enumerate(order, 1):
        v, f = visits[b.seed], b.family
        price = prices[b.proof]
        mode = price["winner"]
        rows.append([b.seed, b.id, v.mode, rank, ranks[b.id], f.size, inside[b.id], b.cells, b.proof, mode,
                     price["n" + mode], price["d" + mode], *tally(hits[b.id])])
        if min(rank, ranks[b.id]) > 3:
            continue
        candidates = []
        for q in choices:
            if q.mask in f.need or q.mask in f.ban:
                continue
            yes = count(panel.n, f.need | {q.mask}, f.ban)
            if 0 < yes < f.size:
                candidates.append((q, yes))
        head = [b.seed, b.id, b.parent, v.mode, v.tests, v.stopped, len(candidates),
                sum(q.binary for q, _ in candidates)]
        if not candidates:
            opportunities.append(head + ["-"] * 7)
            continue
        q, yes = max(candidates, key=lambda x: min(x[1], f.size - x[1]))
        a = panel.profile(f.need | {q.mask}, f.ban)
        c = panel.profile(f.need, f.ban | {q.mask})
        opportunities.append(head + [q.site, q.states, int(q.binary), yes, f.size - yes, a.max_cells, c.max_cells])
    table(output / "leaders.tsv", "seed box mode mass_rank cells_rank mass control_open max_cells proof winner "
          "bound_n bound_d starts outcomes at629", rows)
    table(output / "opportunities.tsv", "seed box parent mode seed_tests stopped questions binary site states "
          "is_binary yes_mass no_mass yes_cells no_cells", opportunities)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("run", "a7", "a9", "a10", "output"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    source, prior, folder = (p / "target-d10" for p in (args.a7, args.a9, args.a10))
    report = data(folder / "disjoint.json")
    compare(report, dict(source_sha256=data(source / "RESULT.json")["source_sha256"], conditional=True,
                         ceiling=628, premise_sha256=pin(prior), focus="80,150,256", pair_focus="84,176",
                         limited_focus="154,158", split_focus="", probe_work=4000000000), "d10 experiment")
    _, columns, _, _, _ = dataset(args.run / "search/warm/original/search/source.pb", source)
    panel = Panel(columns)
    control, roots, trials = observations(args.run, args.a7, panel)
    trace = history(panel, prior, roots, data(prior / "propagation.json"))
    live = {i: chain[-1].kept for i, chain in trace.items() if chain[-1].kept.size}
    visits = load(panel, live, folder, report)
    args.output.mkdir()
    closures(folder, visits, args.output)
    hits = observations_by_box(visits, trials, args.output)
    inside = control_overlap(panel.n, live, control, visits, args.output)
    compare_arms(visits, hits, inside, args.output)
    leaders(panel, source, folder, visits, hits, inside, args.output)


if __name__ == "__main__":
    main()
