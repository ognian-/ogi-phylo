"""Recount the region tests on the joint clade closure.

Run after a14_sweep_amended.sh. Check opposition counts and prices with
a14_blocks.py. This test takes those independently replayed tables as input.
"""
import argparse
from collections import defaultdict
from functools import cache
from pathlib import Path

from a9_report import ratio
from campaign import table
from continued import A12_PINS
from grammar import PUBLICATION
from implications import family
from independent import dataset, hierarchy
from optimal import check
from pair_residual import count
from projections import Panel, records
from resumed import checked_digest, terminals
from strassen_d2 import chart, classes, contract, exterior, inside, quantity


def region_counter(panel, roots):
    common = frozenset.intersection(*(a for a, _, _ in roots.values()))
    parts = hierarchy(panel.n, sorted(common))
    cuts = [k for k in parts[panel.full] if k.bit_count() >= 4]
    check(len(cuts) == 10, "missing cut")
    units = cuts + [t for t in panel.tips if not t & sum(cuts)]
    data = {}
    for k in cuts:
        cols = [c for c in panel.columns if len({x for i, x in enumerate(c[1:]) if k >> i & 1}) > 1]
        rows = chart(panel.n, cols, k, inside(k, common), set())
        ext = [exterior(k, parts, c) for c in cols]
        data[k] = cols, classes(rows, ext)[-1]

    @cache
    def local(k, need, ban):
        cols, winners = data[k]
        rows = chart(panel.n, cols, k, need, ban)
        return quantity(rows, rows), quantity(rows, winners & rows.keys())

    @cache
    def upper(a, b):
        legal = count(panel.n, a, b)
        if not legal:
            return 0, 0
        all_trees = kept = contract(units, a, b)
        for k in cuts:
            need = inside(k, a)
            ban = frozenset(y for y in inside(k, b) if all(x & y in (0, x, y) for x in need))
            total, survivors = local(k, need, ban)
            all_trees *= total
            kept *= survivors
        check(all_trees == legal and 0 <= kept <= legal, "inconsistent contraction")
        return legal, kept

    return upper


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sweep", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    args = parser.parse_args()
    prior = args.data / "larch3-A13-B13.Qmik1IPg/run/plan-d2"
    checked_digest(prior, A12_PINS, PUBLICATION / "benchmark-a13-b13.sha256", Path(prior.name))
    witness = args.data / "larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution/witness.pb"
    panel = Panel(dataset(witness, prior)[1])
    roots = {i: family(panel.n, r) for i, r in terminals(prior).items()}
    roots = {i: (frozenset(a), frozenset(b), m) for i, (a, b, m) in roots.items()}
    baseline = {int(r["box"]): int(r["upper"]) for r in records(PUBLICATION / "strassen/d2-boxes.tsv")
                if r["box"] != "total"}
    extra = {int(r["mask"], 16) for r in records(PUBLICATION / "strassen/d2-required.tsv")}
    menu = {r["site"] + "/" + r["states"]: int(r["mask"], 16) for r in records(prior / "common.tsv")
            if r["required"] == r["forbidden"] == "0"}
    check(len(menu) == 35 and len(extra) == 8, "wrong closure inputs")
    measure = region_counter(panel, roots)
    initial = sum(m for _, _, m in roots.values())
    output, summary = [], []
    for arm in ("amended", "complete"):
        first, last = records(args.sweep / arm / "sweep.tsv")
        check(first["box"] == "99" and first["residual"] == "0" and last["box"] == "107",
              "expected verified exclusion of 99")
    for arm, labels in (("908", ["908/2"]), ("all", list(menu))):
        folder = args.sweep / arm
        opposing = {(int(r["box"]), r["site"] + "/" + r["states"]): int(r["excluded"])
                    for r in records(folder / "block-counterexamples.tsv")}
        closure = iter(records(folder / "block-closure.tsv"))
        # These labels are conditional on each input box. Force them together
        # only within that box, including all eight common requirements.
        forced = defaultdict(set)
        left = defaultdict(list)
        for i, (a, b, m) in roots.items():
            check(measure(a, b) == (m, baseline[i]), "wrong base count")
            for label in labels:
                if not opposing.pop((i, label), True):
                    left[label].append(i)
                    continue
                forced[i].add(label)
            union = a | extra | {menu[q] for q in forced[i]}
            mass, kept = measure(union, b) if baseline[i] else (0, 0)
            cells = panel.profile(union, b).max_cells if kept else 0
            row = next(closure)
            check((i, mass, kept, cells) == tuple(int(row[x]) for x in ("box", "mass", "upper", "cells")),
                  f"incorrect closure for {arm} in box {i}")
            added = ",".join(q for q in labels if q in forced[i] and menu[q] not in a) or "-"
            check(row["added"] == added, f"incorrect additions for {arm} in box {i}")
            check(kept <= baseline[i], "closure grew the upper bound")
            output.append([arm, i, baseline[i], kept, 0 if i == 99 else kept,
                           ",".join(q for q in labels if q in forced[i]) or "-"])
        check(not opposing, "unused opposing row")
        check(next(closure, None) is None, "unused closure row")
        for label in labels:
            summary.append([arm, label, len(left[label]), ",".join(map(str, left[label])) or "-"])
        final = sum(r[4] for r in output if r[0] == arm)
        print(arm, [q for q in labels if not left[q]], final, ratio(final, initial))
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "d2-sweep-closure.tsv", "arm box regions after_joint after_99 forced", output)
    table(args.out / "d2-sweep-opposing.tsv", "arm question count opposing_boxes", summary)


if __name__ == "__main__":
    main()
