#!/usr/bin/env python3
"""Replay repeated A9 clade deductions on pinned A7 refinement families.

Run python3 -B tests/topology_family/propagate.py R21_ARCHIVE A7_RUN A9_RUN
[--case d6] [--output DIR]. Price decisions are checked separately by
best.py. Here the masks, question sets, counts and deductions are rebuilt
from the observations and the complete disjoint A7 terminal list.

Each <case>-propagation.tsv contains one line per round. Sum removed
and retained to recover the input mass. An intermediate kept value
is the next round's mass and does not contribute to retained.
Pair rejections count nonempty cells rejected by their proofs.
"""

import argparse
import csv
from collections import Counter
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path

from intersections import residual
from joint import read
from optimal import check
from pairs import crosses
from profiles import CASES, compare, masks
from projections import records
from questions import controls, families, options
from target import number


ROUNDS = ("round seed step required forbidden mass arity types max_cells proof rejected "
          "stage status kept removed score trees").split()
DEDUCTIONS = ("round index site states binary mask yes_mass no_mass yes_cells no_cells "
              "yes_proof no_proof yes_rejected no_rejected cut_yes cut_no").split()
CROSS = ("round first second yy_mass yn_mass ny_mass nn_mass yy_proof yn_proof "
         "ny_proof nn_proof rejected").split()

LEDGER = ("seed round step stage status arity types max_cells questions pairs direct_rejections "
          "empty_cells pair_rejections forced_present forced_absent mass kept removed retained").split()
CELLS = ("yy", "yn", "ny", "nn")


def selection(text, valid):
    check(type(text) is str, "expected a comma-separated seed list")
    ids = [number(s) for s in text.split(",")] if text else []
    check(ids == sorted(set(ids)) and set(ids) <= valid, "unknown or unordered seed")
    return set(ids)


@dataclass
class Answer:
    index: int
    mask: int
    yes: int
    cut: list
    row: dict


def pair_counts(n, need, ban, mass, a, b):
    """Count the double intersection and derive the other three disjoint cells."""
    both = 0
    if not crosses(a.mask, b.mask):
        both = residual(n, need | {a.mask, b.mask, (1 << n) - 1}, ban)
    sizes = both, a.yes - both, b.yes - both, mass - a.yes - b.yes + both
    check(min(sizes) >= 0 and sum(sizes) == mass, "inconsistent pair intersections")
    return sizes


def survivors(n, need, ban, answers):
    """Intersect all forced facts simultaneously, including conflicting ones."""
    for q in answers:
        compare(q.row, dict(cut_yes=str(int(q.cut[0])), cut_no=str(int(q.cut[1]))),
                f"round {q.row['round']} question {q.index}")
    present = {q.mask for q in answers if q.cut[1]}
    absent = {q.mask for q in answers if q.cut[0]}
    a, b = need | present, ban | absent
    # Each offered mask is individually feasible in the parent. Only
    # the newly required clades can introduce crossings with each other.
    left = 0
    if not a & b and not any(crosses(x, y) for x, y in combinations(present, 2)):
        left = residual(n, a | {(1 << n) - 1}, b)
    return a, b, left


class Audit:
    def __init__(self, folder, archive, prior, case):
        self.report = report = read(folder / "propagation.json")
        self.scored = report["partitioned"]
        check(type(self.scored) is bool, "invalid terminal mode")
        check(not self.scored or case in ("d5", "d7", "d8"), "missing control optimum")
        plan, self.panel, self.roots, self.menu, digest = families(archive, prior, case, self.scored)
        self.n = self.panel.n
        self.ceiling = plan.get("conditional_upper", plan["upper"])
        compare(report, dict(schema="larch3.propagation.v1", source_sha256=plan["source_sha256"],
                             conditional="conditional_upper" in plan, ceiling=self.ceiling,
                             premise_sha256=digest, roots=len(self.roots)), "propagation identity")
        self.focus = selection(report["focus"], self.roots.keys())
        self.pair_focus = selection(report["pair_focus"], self.focus)
        self.expected, self.counts = controls(archive, case, plan, self.panel)
        self.rounds = records(folder / "rounds.tsv", ROUNDS)
        self.questions = records(folder / "deductions.tsv", DEDUCTIONS)
        self.cross = records(folder / "cross.tsv", CROSS)
        self.ledger = []
        self.proofs = self.winners = self.initial = self.largest = 0

    def proof(self, value):
        self.proofs += 1
        check(value == str(self.proofs), f"expected proof {self.proofs}, got {value}")

    def singles(self, serial, need, ban, mass):
        answers = []
        for i, (q, yes, a, b) in enumerate(options(self.panel, self.menu, need, ban, mass), 1):
            label = f"round {serial} deduction {i}"
            row = next(self.questions, None)
            check(row is not None, f"missing {label}")
            no = residual(self.n, need | {self.panel.full}, ban | {q.mask})
            check(no > 0 and yes + no == mass, f"{label} lost refinements")
            compare(row, dict(round=str(serial), index=str(i), site=str(q.site), states=str(q.states),
                              binary=str(int(q.binary)), mask=f"{q.mask:x}", yes_mass=str(yes),
                              no_mass=str(no), yes_cells=str(a.max_cells), no_cells=str(b.max_cells)), label)
            self.proof(row["yes_proof"])
            self.proof(row["no_proof"])
            cut = [number(row[f"{side}_rejected"]) for side in ("yes", "no")]
            check(max(cut) <= 1, f"invalid rejection at {label}")
            if cut[0]:
                check(not self.counts(need | {q.mask}, ban), f"{label} rejected a known optimum on yes")
            if cut[1]:
                check(not self.counts(need, ban | {q.mask}), f"{label} rejected a known optimum on no")
            answers.append(Answer(i, q.mask, yes, cut, row))
        return answers

    def pairs(self, serial, need, ban, mass, answers):
        empty = rejected = 0
        for a, b in combinations(answers, 2):
            label = f"round {serial} pair {a.index},{b.index}"
            row = next(self.cross, None)
            check(row is not None, f"missing {label}")
            compare(row, dict(round=str(serial), first=str(a.index), second=str(b.index)), label)
            flags = number(row["rejected"])
            check(flags < 16, f"invalid rejection bits in {label}")
            live = set()
            sizes = pair_counts(self.n, need, ban, mass, a, b)
            for i, (cell, size) in enumerate(zip(CELLS, sizes, strict=True)):
                check(row[f"{cell}_mass"] == str(size), f"wrong {cell} mass in {label}")
                proof = row[f"{cell}_proof"]
                failed = flags >> i & 1
                if not size:
                    check(proof == "0" and not failed, f"priced empty {cell} cell in {label}")
                    empty += 1
                    continue
                self.proof(proof)
                if failed:
                    yes = {q.mask for q, sign in zip((a, b), cell) if sign == "y"}
                    no = {a.mask, b.mask} - yes
                    check(not self.counts(need | yes, ban | no), f"{label} cut a known optimum in {cell}")
                    rejected += 1
                else:
                    live.add(divmod(i, 2))
            # Each partner partitions a fixed answer into two cells.
            # One partner with no surviving cell rules out the answer.
            for axis, question in enumerate((a, b)):
                for value in (0, 1):
                    if not any(point[axis] == value for point in live):
                        question.cut[value] = 1
        return empty, rejected

    def seed(self, seed, source):
        need, ban = (masks(source[key], self.n) for key in ("required", "forbidden"))
        mass = residual(self.n, need | {self.panel.full}, ban)
        check(mass > 0 and str(mass) == source["mass"], f"changed A7 mass at seed {seed}")
        self.initial += mass
        step = 0
        while True:
            serial = len(self.ledger) + 1
            step += 1
            label = f"round {serial} seed {seed} step {step}"
            row = next(self.rounds, None)
            check(row is not None, f"missing {label}")
            check(masks(row["required"], self.n) == need and masks(row["forbidden"], self.n) == ban,
                  f"incorrect inherited facts at {label}")
            p = self.panel.profile(need, ban)
            compare(row, dict(round=str(serial), seed=str(seed), step=str(step), mass=str(mass),
                              arity=str(p.arity), types=str(p.types), max_cells=str(p.max_cells)), label)
            self.proof(row["proof"])
            check(row["rejected"] in ("0", "1"), f"invalid root decision at {label}")

            stage = "root"
            answers = []
            pairs = direct = empty = rejected = 0
            if row["rejected"] == "1":
                status, kept = "rejected", 0
            elif seed not in self.focus:
                status, kept = "carried", mass
            else:
                stage = "single"
                answers = self.singles(serial, need, ban, mass)
                direct = sum(sum(q.cut) for q in answers)
                if not direct and len(answers) >= 2 and seed in self.pair_focus:
                    stage = "pair"
                    pairs = len(answers) * (len(answers) - 1) // 2
                    empty, rejected = self.pairs(serial, need, ban, mass, answers)
                new_need, new_ban, kept = survivors(self.n, need, ban, answers)
                if any(any(q.cut) for q in answers):
                    check(0 <= kept < mass, f"forced facts did not reduce mass at {label}")
                    status = "reduce" if kept else "closed"
                else:
                    check(kept == mass, f"unexplained reduction at {label}")
                    status = "fixed"

            compare(row, dict(stage=stage, status=status, kept=str(kept), removed=str(mass - kept)), label)
            # Successive differences are disjoint. Only the last kept
            # family belongs in the residual, never a previous prefix.
            self.ledger.append(dict(seed=seed, round=serial, step=step, stage=stage, status=status,
                                    arity=p.arity, types=p.types, max_cells=p.max_cells,
                                    questions=len(answers), pairs=pairs, direct_rejections=direct,
                                    empty_cells=empty, pair_rejections=rejected,
                                    forced_present=sum(q.cut[1] for q in answers),
                                    forced_absent=sum(q.cut[0] for q in answers),
                                    mass=mass, kept=kept, removed=mass - kept,
                                    retained=kept if status != "reduce" else 0))
            if not self.scored or status == "reduce":
                compare(row, dict(score="-", trees="-"), label)
            if status == "reduce":
                need, ban, mass = new_need, new_ban, kept
                continue
            count = self.counts(need, ban)
            check(kept or not count, f"{label} excluded a known optimum")
            self.winners += count
            if self.scored:
                compare(row, dict(score=str(self.ceiling) if count else "-", trees=str(count)), label)
            if kept:
                self.largest = max(self.largest, p.max_cells)
            return

    def verify(self):
        for seed, source in self.roots.items():
            self.seed(seed, source)
        for stream in (self.rounds, self.questions, self.cross):
            check(next(stream, None) is None, "surplus propagation record")
        counts = Counter(row["status"] for row in self.ledger)

        def total(key):
            return sum(row[key] for row in self.ledger)

        retained = total("retained")
        cuts = total("forced_present") + total("forced_absent")
        check(total("removed") + retained == self.initial, "incomplete mass ledger")
        check(self.winners == self.expected, "lost a known optimum")
        live = counts["fixed"] + counts["carried"]
        # The final common-clade proof is checked separately.
        compare(self.report, dict(rounds=len(self.ledger), questions=total("questions"), pairs=total("pairs"),
                                  reductions=counts["reduce"], cuts=cuts,
                                  proofs=self.proofs + bool(live), excluded=counts["closed"] + counts["rejected"],
                                  open=live, max_cells=str(self.largest), residual=str(retained)), "summary")
        if self.scored:
            compare(self.report, dict(score=self.ceiling, trees=str(self.winners)), "aggregate optimum")
        else:
            check("score" not in self.report and "trees" not in self.report, "unexpected aggregate score")


def audit(archive, prior, current, case, output):
    folder = current / ("target-d10" if case == "d10" else f"plan-{case}")
    replay = Audit(folder, archive, prior, case)
    replay.verify()
    if output:
        output.mkdir(parents=True, exist_ok=True)
        with (output / f"{case}-propagation.tsv").open("w") as stream:
            writer = csv.DictWriter(stream, fieldnames=LEDGER, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(replay.ledger)
    keys = ("roots", "rounds", "questions", "pairs", "open", "excluded")
    print(case, "verified", *(f"{k}={replay.report[k]}" for k in keys), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.prior, args.current, case, args.output)


if __name__ == "__main__":
    main()
