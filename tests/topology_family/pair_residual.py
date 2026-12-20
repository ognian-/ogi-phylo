#!/usr/bin/env python3
"""Count residual A9 pair constraints after all mandatory clade deductions.

Run python3 -B tests/topology_family/pair_residual.py A9_RUN OUT_DIR.
The A9 prices and ancestor coverage are premises checked by best.py and
propagate.py. Here the four masses of each pair are recomputed and all
rejected combinations from the same seed are enforced simultaneously.
Counts refer to named binary refinements, regardless of score.
"""

import argparse
import csv
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

from intersections import residual
from joint import read
from optimal import check
from pairs import crosses
from profiles import masks
from projections import records
from propagate import CELLS, CROSS, DEDUCTIONS, ROUNDS
from target import number


def natural(text):
    check(text.isdecimal() and str(int(text)) == text, "invalid refinement count")
    return int(text)


def count(n, need, ban):
    if need & ban or any(crosses(x, y) for x, y in combinations(need, 2)):
        return 0
    return residual(n, need | {(1 << n) - 1}, ban)


def simplify(clauses, need, ban):
    """Signed mask m means present, -m means absent. Discard true clauses."""
    known = set()
    for m in {abs(x) for c in clauses for x in c}:
        if m in need:
            known.add(m)
        elif m in ban or any(crosses(m, x) for x in need):
            known.add(-m)
    false = {-m for m in known}
    return {c - false for c in clauses if not c & known}


def survivors(n, need, ban, clauses):
    """Partition by disjoint decisions, leaving unconstrained masks unassigned."""
    visits = 0

    def visit(a, b, todo):
        nonlocal visits
        visits += 1
        check(visits <= 20000, "pair partition exceeds the diagnostic search budget")
        while todo:
            todo = simplify(todo, a, b)
            if frozenset() in todo:
                return
            if not todo:
                break
            forced = {next(iter(c)) for c in todo if len(c) == 1}
            if not forced:
                degree = Counter(abs(m) for c in todo for m in c)
                pivot = min(degree, key=lambda x: (-degree[x], x))
                yield from visit(a | {pivot}, b, todo)
                yield from visit(a, b | {pivot}, todo)
                return
            present = {m for m in forced if m > 0}
            if (any(-m in forced for m in present) or
                    any(crosses(x, y) for x, y in combinations(present, 2))):
                return
            a = a | present
            b = b | {-m for m in forced if m < 0}
        mass = count(n, a, b)
        if mass:
            yield a, b, mass

    yield from visit(need, ban, clauses)


def evidence(n, row, answers, pairs):
    """Use mask identity across rounds even when the question indices change."""
    need, ban = (masks(row[k], n) for k in ("required", "forbidden"))
    total = natural(row["mass"])
    check(count(n, need, ban) == total > 0, "wrong family size")
    keys = [int(q["mask"], 16) for q in answers]
    check(len(set(keys)) == len(keys), "duplicate question")
    for i, (q, m) in enumerate(zip(answers, keys), 1):
        yes = natural(q["yes_mass"])
        check(number(q["index"]) == i and 0 < yes < total and
              yes + natural(q["no_mass"]) == total and count(n, need | {m}, ban) == yes,
              "wrong question marginal")
    expected = list(combinations(range(len(keys)), 2)) if row["stage"] == "pair" else []
    check(len(pairs) == len(expected), "missing or surplus A9 pairs")
    for (i, j), pair in zip(expected, pairs):
        check((number(pair["first"]), number(pair["second"])) == (i + 1, j + 1), "misordered pair")
        a, b = keys[i], keys[j]
        both = count(n, need | {a, b}, ban)
        x, y = (natural(answers[k]["yes_mass"]) for k in (i, j))
        sizes = both, x - both, y - both, total - x - y + both
        flags = number(pair["rejected"])
        check(flags < 16, "invalid pair rejection bits")
        for bit, (label, size) in enumerate(zip(CELLS, sizes)):
            failed = flags >> bit & 1
            check(natural(pair[label + "_mass"]) == size and
                  bool(number(pair[label + "_proof"])) == bool(size) and (size or not failed),
                  "wrong pair cell")
            if failed:
                # The forbidden conjunction becomes a disjunction of its negations.
                yield frozenset(-m if s == "y" else m for m, s in zip((a, b), label))


def text(values):
    return ",".join(f"{m:x}" for m in sorted(values)) or "-"


def audit_seed(case, n, seed, rows, answers, pairs, tables):
    where = f"{case} seed {seed}"
    cuts = []
    prev = None
    for step, r in enumerate(rows, 1):
        serial = number(r["round"])
        need, ban = (masks(r[k], n) for k in ("required", "forbidden"))
        check(number(r["step"]) == step and (prev is None or prev == (need, ban, r["mass"])),
              f"{where} did not inherit the previous cuts")
        questions = answers[serial]
        cuts.extend(evidence(n, r, questions, pairs[serial]))
        a = need | {int(q["mask"], 16) for q in questions if q["cut_no"] == "1"}
        b = ban | {int(q["mask"], 16) for q in questions if q["cut_yes"] == "1"}
        kept = 0 if r["rejected"] == "1" else count(n, a, b)
        check(natural(r["kept"]) == kept and natural(r["removed"]) + kept == natural(r["mass"]),
              f"{where} inconsistent A9 cuts")
        check((r["status"] == "reduce") == (step < len(rows)), f"{where} incomplete rounds")
        prev = a, b, r["kept"]

    clauses = set(cuts)
    boxes = list(survivors(n, a, b, clauses)) if kept else []
    left = sum(size for _, _, size in boxes)
    check(0 <= left <= kept, f"{where} mass outside parent")
    for i, (yes, no, size) in enumerate(boxes, 1):
        check(not simplify(clauses, yes, no), f"{where} unresolved pair at box {i}")
        tables["boxes"].append([case, seed, i, size, text(yes - a), text(no - b)])
    decisions = Counter()
    if left:
        for q in questions:
            m = int(q["mask"], 16)
            present = sum(size if m in x else 0 if m in y else count(n, x | {m}, y)
                          for x, y, size in boxes)
            check(0 <= present <= left, f"{where} invalid support")
            status = "required" if present == left else "forbidden" if not present else "variable"
            if status != "variable":
                check(sum(count(n, x, y | {m}) for x, y, _ in boxes) == left - present,
                      f"{where} complementary count mismatch")
            decisions[status] += 1
            tables["support"].append([case, seed, q["site"], q["states"], q["binary"], q["mask"],
                                      present, left - present, status])
    largest = max((size for _, _, size in boxes), default=0)
    tables["residual"].append([case, seed, len(rows), sum(r["stage"] == "pair" for r in rows),
                               len(cuts), len(clauses), len(boxes), decisions["required"],
                               decisions["forbidden"], rows[0]["mass"], kept, kept - left, left,
                               largest, left - largest])
    print(where, "boxes", len(boxes), "removed", kept - left, "remaining", left, flush=True)
    return left


def audit(folder, case, targets, tables):
    base = folder / f"plan-{case}"
    plan = read(base / "RESULT.json")
    report = read(base / "propagation.json")
    check(report["source_sha256"] == plan["source_sha256"] and
          set(map(int, report["pair_focus"].split(","))) == set(targets), "unexpected A9 inputs")
    histories, answers, pairs = defaultdict(list), defaultdict(list), defaultdict(list)
    for i, row in enumerate(records(base / "rounds.tsv", ROUNDS), 1):
        check(number(row["round"]) == i, "misordered rounds")
        histories[number(row["seed"])].append(row)
    for name, fields, out in (("deductions", DEDUCTIONS, answers), ("cross", CROSS, pairs)):
        for row in records(base / f"{name}.tsv", fields):
            out[number(row["round"])].append(row)
    check(sum(map(len, pairs.values())) == report["pairs"] and
          set(pairs) <= {number(r["round"]) for s in targets for r in histories[s]},
          "incomplete pair scope")
    masses = {s: natural(rows[-1]["kept"]) for s, rows in histories.items()}
    total = sum(masses.values())
    check(str(total) == report["residual"], "wrong panel total")
    for seed in targets:
        check(seed in masses, "missing paired seed")
        masses[seed] = audit_seed(case, plan["leaves"], seed, histories[seed], answers, pairs, tables)
    left = sum(masses.values())
    largest = min(masses, key=lambda s: (-masses[s], s))
    tables["panel"].append([case, total, total - left, left, largest, masses[largest], left - masses[largest]])


HEADERS = {
    "residual": "case seed rounds paired_rounds rejected_cells clauses boxes new_required new_forbidden "
                "a7_mass a9_mass removed surviving largest_box outside_largest",
    "boxes": "case seed box mass added_required added_forbidden",
    "support": "case seed site states binary mask present absent status",
    "panel": "case a9_mass removed surviving largest_seed largest_mass outside_largest",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    tables = defaultdict(list)
    audit(args.run, "d2", (50,), tables)
    audit(args.run, "d6", (313, 315, 411), tables)
    args.out.mkdir(parents=True, exist_ok=True)
    for name, header in HEADERS.items():
        with (args.out / f"pair-{name}.tsv").open("w") as stream:
            writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
            writer.writerow(header.split())
            writer.writerows(tables[name])


if __name__ == "__main__":
    main()
