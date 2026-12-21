"""Recompute the 74 frozen d2 ranks, every price proof, and the exact complementary boxes.

Run after a14_sweep.sh. Inputs are the sweep output and a directory for the two tables.
"""

import argparse
from collections import Counter
from fractions import Fraction
from pathlib import Path

from a6_report import records
from a9_report import ratio
from a13_d2 import NEXT, orders, questions, signed
from best import Audit
from boxes import Box, constraints, partition, ranked
from campaign import data, table
from continued import A12_PINS
from grammar import PUBLICATION
from implications import family
from independent import dataset
from optimal import check
from pair_residual import count
from projections import Panel
from propagate import CELLS
from resumed import checked_digest, terminals


POLICIES = ("balanced", "mass", "history", "largest", "signed")
CAPS = (25000000, 100000000, 0)


class Prefix:
    """The ordinary price checker reads best.tsv and variants.tsv under a prefix."""

    def __init__(self, path):
        self.path = path

    def __truediv__(self, item):
        return self.path / ("sweep-" + item)


def counts(plan, owners):
    held = {owners[i] for i in NEXT}
    seen, losses = Counter(), Counter()
    for r in records(plan / "trials.tsv"):
        if owners[int(r["parent"])] in held:
            continue
        a, b = int(r["first_mask"], 16), int(r["second_mask"], 16)
        for k, name in enumerate(CELLS):
            if int(r[name + "_mass"]):
                key = signed(a, b, name)
                seen[key] += 1
                losses[key] += int(r["rejected"]) >> k & 1
    return seen, losses


def menu(panel, root, plan, frozen, history):
    seen, losses = history
    rates = {k: Fraction(losses[k], n) for k, n in seen.items()}
    rules, labels, masses, forecast = orders(panel, root, questions(plan), rates)
    rules["mass"] = sorted(masses, key=lambda x: -max(masses[x]))
    rows = {}
    for pair, size in masses.items():
        labels_key = tuple(x for side in labels[pair] for x in side)
        score = forecast[pair]
        if frozen is not None:
            old = frozen[root.index, labels_key]
            for mode in ("balanced", "mass", "history"):
                check(int(old[mode]) == 1 + rules[mode].index(pair), "rank changed since A13")
            check(old["predicted_fraction"] == ratio(score.numerator, score.denominator * root.mass),
                  "forecast changed since A13")
        rows[pair] = dict(labels=labels_key, counts=size, forecast=score,
                          balanced=1 + rules["balanced"].index(pair), seen=[seen[signed(*pair, k)] for k in CELLS],
                          failed=[losses[signed(*pair, k)] for k in CELLS])
    return rows, rules


def verify_row(raw, root, expected, policy, rank):
    history = policy in ("history", "signed")
    check(int(raw["box"]) == root.index and int(raw["rank"]) == rank and
          int(raw["balanced"]) == expected["balanced"], "wrong pair ordering")
    check(tuple(int(raw[col]) for col in ("site_a", "states_a", "site_b", "states_b"))
          == expected["labels"], "wrong question labels")
    sizes = tuple(int(raw[k]) for k in CELLS)
    check(sizes == expected["counts"], "wrong cell masses")
    for field in ("seen", "failed"):
        check([int(raw[k + "_" + field]) for k in CELLS] ==
              (expected[field] if history else [0] * 4), "wrong transfer frequencies")
    score = expected["forecast"] if history else max(sizes)
    check(Fraction(int(raw["num"]), int(raw["den"])) == score, "wrong ranking fraction")
    values = [Fraction(int(raw[k + "_failed"]) * sizes[i], int(raw[k + "_seen"]) or 1)
              for i, k in enumerate(CELLS)]
    heavy = max(range(4), key=lambda k: (values[k], sizes[k]))
    check(int(raw["heavy"]) == heavy, "wrong heavy signed answer")
    return [heavy] if policy in ("largest", "signed") else [k for k in range(4) if sizes[k]]


def complete_answers(panel, root, menu):
    variables = [q.mask for q, _ in ranked(panel.n, menu, root)]
    check(len(variables) <= 12, "complete assignment limit")
    total = 0
    for code in range(1 << len(variables)):
        yes = {m for i, m in enumerate(variables) if code >> i & 1}
        a = root.need | yes
        b = root.ban | (set(variables) - yes)
        size = count(panel.n, a, b)
        if size:
            yield a, b, size
            total += size
    check(total == root.mass, "incomplete signed partition")


def run(panel, archive, a7, sweep, domains, owners, policy, cap, menu=None):
    key = f"{policy}-{cap}" if menu is None else policy
    output = sweep / key
    audit = Audit(archive, a7 / "plan-d2", Prefix(output), "d2")
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        check((output / name).read_bytes() == (a7 / "plan-d2" / name).read_bytes(), "changed price premise")
    report, menu_rows, cells, children = (iter(records(output / f"sweep{suffix}.tsv"))
                                         for suffix in ("", "-menu", "-cells", "-boxes"))
    single = policy in ("signed", "largest")
    ans = []
    for i, (root, entries, rules) in domains.items():
        row = next(report)
        check(int(row["box"]) == i and int(row["seed"]) == owners[i] and row["policy"] == policy and
              int(row["budget"]) == cap and int(row["initial"]) == root.mass, "wrong sweep identity")
        order = [] if policy == "complete" else rules[dict(largest="mass", signed="history",
                                                            amended="balanced").get(policy, policy)]
        tests = int(row["tests"])
        check(0 <= tests <= len(order) == int(row["pairs"]), "incorrect pair count")
        clauses = set()
        setup = int(row["setup"])
        work = 0
        start = audit.total.proofs
        for rank, pair in enumerate(order, 1):
            answers = verify_row(next(menu_rows), root, entries[pair], policy, rank)
            check((rank <= tests) == (not cap or setup + work < cap), "incorrect budget stop")
            if rank > tests:
                continue
            for k in answers:
                raw = next(cells)
                check((int(raw["box"]), int(raw["rank"]), int(raw["answer"])) == (i, rank, k),
                      "mislinked cell")
                rejected = int(raw["rejected"])
                assignment = signed(*pair, CELLS[k])
                yes = {m for m in assignment if m > 0}
                no = {-m for m in assignment if m < 0}
                before = audit.total.work
                audit.verify("pair", root.need | yes, root.ban | no, raw["proof"], rejected)
                check(int(raw["work"]) >= audit.total.work - before, "price cost omitted")
                work += int(raw["work"])
                if rejected:
                    clauses.add(frozenset(-m for m in assignment))
        check(work == int(row["trials"]), "wrong trial work")
        trial_count = audit.total.proofs - start
        check(not single or trial_count == tests, "wrong single answer count")
        subtotal = kept = live = largest = 0
        boxes = (complete_answers(panel, root, menu) if policy == "complete"
                 else partition(panel.n, root.need, root.ban, root.mass, clauses))
        for a, b, size in boxes:
            child = next(children)
            need, ban = constraints(child, panel.n)
            check(int(child["box"]) == i and (need | {panel.full}, ban, int(child["mass"])) == (a, b, size),
                  "wrong disjoint complement")
            rejected = int(child["rejected"])
            chart = panel.profile(a, b).max_cells
            check(chart == int(child["max_cells"]), "wrong chart size")
            audit.verify("global", a, b, child["proof"], rejected)
            subtotal += size
            if not rejected:
                live += 1
                kept += size
                largest = max(largest, chart)
        check(tuple(int(row[k]) for k in ("subtotal", "residual", "open", "max_cells")) ==
              (subtotal, kept, live, largest), "wrong sweep totals")
        ans.append([policy, cap, i, setup, work, int(row["finish"]), tests, trial_count,
                    len(clauses), live, root.mass, subtotal, kept, ratio(kept, root.mass), largest])
    audit.finish()
    for stream in (report, menu_rows, cells, children):
        check(next(stream, None) is None, "unexpected trailing data")
    return ans, audit.total.proofs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sweep", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    parser.add_argument("--amended", action="store_true", help="audit the two post-filter runs only")
    args = parser.parse_args()
    archive = args.data / "larch3-r21.e5SIe8JE"
    a7 = args.data / "larch3-A7-B7.0SleUZVm/run"
    plan = args.data / "larch3-A13-B13.Qmik1IPg/run/plan-d2"
    checked_digest(plan, A12_PINS, PUBLICATION / "benchmark-a13-b13.sha256", Path(plan.name))
    witness = archive / "candidate/panels/validation/cold/d2/solution/witness.pb"
    panel = Panel(dataset(witness, plan)[1])
    origins = {int(r["box"]): int(r["seed"]) for r in records(plan / "schedule.tsv")}
    owners = {int(r["id"]): origins[int(r["seed"])] for r in records(plan / "boxes.tsv")}
    history = counts(plan, owners)
    roots = terminals(plan)
    if args.amended:
        extra = {int(r["mask"], 16) for r in records(PUBLICATION / "strassen/d2-required.tsv")}
        domains = {}
        for i in (99, 107):
            a, b, _ = family(panel.n, roots[i])
            a |= extra
            root = Box(i, a, b, count(panel.n, a, b), panel.profile(a, b).max_cells, False)
            domains[i] = root, *menu(panel, root, plan, None, history)
        result = []
        for policy in ("amended", "complete"):
            rows, proofs = run(panel, archive, a7, args.sweep, domains, owners, policy, 0, questions(plan))
            costs = [data(args.sweep / "metrics" / f"{policy}.{step}.json") for step in ("produce", "verify")]
            check(all(b["complete"] for b in costs), "unfinished amended run")
            result.extend(r + [proofs, costs[0]["work"], costs[1]["work"]] for r in rows)
        args.out.mkdir(parents=True, exist_ok=True)
        table(args.out / "d2-sweep-amended.tsv",
              "policy budget box setup trials finish pairs answers clauses open initial after_clauses "
              "residual fraction max_cells run_proofs run_work run_verify", result)
        return
    frozen = {(int(r["a13_box"]), tuple(int(r[k]) for k in ("site_a", "states_a", "site_b", "states_b"))): r
              for r in records(PUBLICATION / "A13-B13/d2-next.tsv")}
    domains = {}
    for i in sorted(NEXT):
        r = roots[i]
        root = Box(i, *family(panel.n, r), int(r["max_cells"]), False)
        domains[i] = root, *menu(panel, root, plan, frozen, history)
    check(len(frozen) == sum(len(rows) for _, rows, _ in domains.values()) == 74, "wrong frozen panel")
    initial = sum(int(r["mass"]) for r in roots.values())
    selected = sum(r.mass for r, _, _ in domains.values())
    regional = {int(r["box"]): int(r["upper"]) for r in records(PUBLICATION / "strassen/d2-boxes.tsv")
                if r["box"] != "total"}
    check(regional.keys() == roots.keys(), "wrong regional ledger")
    by_box, results = [], []
    for cap in CAPS:
        for policy in POLICIES:
            print(policy, cap, flush=True)
            rows, proofs = run(panel, archive, a7, args.sweep, domains, owners, policy, cap)
            by_box.extend(rows)
            budget = [data(args.sweep / "metrics" / f"{policy}-{cap}.{step}.json")
                      for step in ("produce", "verify")]
            check(all(b["complete"] for b in budget), "unfinished run")
            retained = sum(r[12] for r in rows)
            combined = regional.copy()
            for row in rows:
                combined[row[2]] = min(combined[row[2]], row[12])
            panel_left = initial - selected + retained
            results.append([policy, cap, sum(r[6] for r in rows), sum(r[7] for r in rows), proofs,
                            sum(sum(r[3:6]) for r in rows), *(b["work"] for b in budget),
                            ratio(retained, selected), ratio(panel_left, initial), panel_left,
                            sum(combined.values()), ratio(sum(combined.values()), initial)])
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "d2-sweep.tsv",
          "policy budget pairs answers proofs visits work verify selected_fraction panel_fraction "
          "panel_residual with_regions with_regions_fraction", results)
    table(args.out / "d2-sweep-boxes.tsv",
          "policy budget box setup trials finish pairs answers clauses open initial after_clauses "
          "residual fraction max_cells", by_box)


if __name__ == "__main__":
    main()
