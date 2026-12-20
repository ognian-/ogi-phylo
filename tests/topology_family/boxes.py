#!/usr/bin/env python3
"""Replay A10 disjoint refinement counts and ranked complementary questions.

Run python3 -B tests/topology_family/boxes.py R21_ARCHIVE A7_RUN A9_RUN A10_RUN
[--case d2] [--output DIR]. The A9 artifacts must match the published pins.
A10 price decisions, common clades and optimal controls are checked separately.

Each <case>-boxes.tsv records one live A9 seed per line. The four disjoint
losses inherited_removed, rejected, fresh_removed and children_rejected
measure mass lost to prior clauses, inherited prices, new clauses and child
prices, respectively. Their sum plus residual must equal initial. The boxes
and final columns count inherited and replacement boxes before repricing.
"""

import argparse
import csv
from collections import defaultdict
from dataclasses import dataclass
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from grammar import PUBLICATION
from joint import read
from optimal import check
from pair_residual import count, evidence, natural, simplify, survivors
from profiles import CASES, compare, masks
from projections import records
from propagate import CELLS, CROSS, DEDUCTIONS, ROUNDS, selection
from questions import families
from target import number


BOXES = "id seed parent required forbidden mass arity types max_cells proof rejected score trees".split()
TRIALS = ("parent test first_site first_states first_mask second_site second_states second_mask "
          "yy_mass yn_mass ny_mass nn_mass yy_proof yn_proof ny_proof nn_proof rejected work").split()
VISITS = ("seed initial clauses boxes inherited parent mode questions tests work stopped final open "
          "residual").split()
PINS = ("RESULT.json", "propagation.json", "rounds.tsv", "deductions.tsv",
        "cross.tsv", "best.tsv", "variants.tsv", "common.tsv")
LEDGER = ("seed mode initial clauses boxes inherited_removed inherited rejected "
          "parent questions tests stopped work fresh_clauses final fresh_removed "
          "children_rejected open residual max_cells").split()


def pin(folder):
    """Bind the entire ordered A9 premise, including evidence for empty families."""
    published = {}
    for line in (PUBLICATION / "benchmark-a9-b9.sha256").read_text().splitlines():
        digest, name = line.split()
        published[name] = digest
    aggregate = sha256()
    for name in PINS:
        item = sha256()
        with (folder / name).open("rb") as stream:
            for chunk in iter(lambda: stream.read(1 << 20), b""):
                aggregate.update(chunk)
                item.update(chunk)
        check(item.hexdigest() == published[f"{folder.name}/{name}"], f"foreign A9 {name}")
    return aggregate.hexdigest()


def constraints(row, n):
    return masks(row["required"], n), masks(row["forbidden"], n)


def premises(folder, report, roots, n):
    """Replay all ancestor reductions. Masks, unlike question ranks, persist across rounds."""
    answers, pairs = defaultdict(list), defaultdict(list)
    for name, fields, grouped, key in (("deductions", DEDUCTIONS, answers, "questions"),
                                       ("cross", CROSS, pairs, "pairs")):
        for row in records(folder / f"{name}.tsv", fields):
            grouped[number(row["round"])].append(row)
        check(sum(map(len, grouped.values())) == report[key], f"incomplete A9 {name}")
    rounds = records(folder / "rounds.tsv", ROUNDS)
    live = {}
    serial = 0
    for seed, source in roots.items():
        need, ban = constraints(source, n)
        mass = natural(source["mass"])
        clauses = set()
        step = 0
        while True:
            step += 1
            serial += 1
            label = f"A9 seed {seed} step {step}"
            row = next(rounds, None)
            check(row is not None and constraints(row, n) == (need, ban), f"wrong masks at {label}")
            compare(row, dict(round=str(serial), seed=str(seed), step=str(step), mass=str(mass)), label)
            qs = answers.pop(serial, [])
            clauses.update(evidence(n, row, qs, pairs.pop(serial, [])))
            need |= {int(q["mask"], 16) for q in qs if q["cut_no"] == "1"}
            ban |= {int(q["mask"], 16) for q in qs if q["cut_yes"] == "1"}
            kept = 0 if row["rejected"] == "1" else count(n, need, ban)
            check(0 <= kept <= mass, f"expanded {label}")
            compare(row, dict(kept=str(kept), removed=str(mass - kept)), label)
            if row["status"] == "reduce":
                check(0 < kept < mass, f"no reduction at {label}")
                mass = kept
                continue
            if kept:
                check(kept == mass and row["status"] in ("carried", "fixed"), f"wrong live {label}")
                live[seed] = need, ban, mass, clauses
            else:
                check(row["status"] in ("rejected", "closed"), f"wrong exclusion at {label}")
            break
    check(next(rounds, None) is None and not answers and not pairs, "surplus A9 records")
    for (a, b, _, _), (x, y, _, _) in combinations(live.values(), 2):
        check(a & y or b & x, "missing separating decision between A9 seeds")
    compare(report, dict(roots=len(roots), rounds=serial, open=len(live), excluded=len(roots) - len(live),
                         residual=str(sum(m for _, _, m, _ in live.values()))), "A9 input")
    return live


@dataclass
class Box:
    index: int
    need: set
    ban: set
    mass: int
    cells: int
    rejected: bool


def ranked(n, menu, box):
    choices = []
    for q in menu:
        if q.mask in box.need or q.mask in box.ban:
            continue
        yes = count(n, box.need | {q.mask}, box.ban)
        no = box.mass - yes
        check(min(yes, no) >= 0, f"invalid support at site {q.site}")
        if yes and no:
            choices.append((q, yes))
    return sorted(choices, key=lambda x: (-min(x[1], box.mass - x[1]), x[0].site, x[0].states))


def probes(choices, mode):
    if mode == "pair":
        for j in range(1, len(choices)):
            for i in range(j):
                yield choices[i], choices[j]
    else:
        for first in choices[:1] if mode == "split" else choices:
            yield first, None


def cell_counts(n, box, first, second):
    a, yes = first
    if not second:
        return yes, 0, box.mass - yes, 0
    b, other = second
    both = count(n, box.need | {a.mask, b.mask}, box.ban)
    return both, yes - both, other - both, box.mass - yes - other + both


def cuts(first, second, flags):
    keys = [first[0].mask]
    if second:
        keys.append(second[0].mask)
    for i, label in enumerate(CELLS):
        if flags >> i & 1:
            yield frozenset(-m if s == "y" else m for m, s in zip(keys, label))


def partition(n, need, ban, mass, clauses):
    """Check that every output satisfies the clauses and has a disjoint decision path."""
    boxes = list(survivors(n, need, ban, clauses))
    for a, b, size in boxes:
        check(need <= a and ban <= b and size > 0 and not simplify(clauses, a, b),
              "unresolved clause or missing fact")
    for (a, b, _), (x, y, _) in combinations(boxes, 2):
        check(a & y or b & x, "overlapping decisions")
    check(sum(size for _, _, size in boxes) <= mass, "partition exceeds initial mass")
    return boxes


class Audit:
    def __init__(self, archive, prior, ancestor, folder, case):
        digest = pin(ancestor)
        old = read(ancestor / "propagation.json")
        plan, self.panel, roots, self.menu, a7 = families(archive, prior, case, old["partitioned"])
        self.n = self.panel.n
        self.report = report = read(folder / "disjoint.json")
        self.scored = report["partitioned"]
        check(type(self.scored) is bool, "invalid partitioned flag")
        identity = dict(source_sha256=plan["source_sha256"], conditional="conditional_upper" in plan,
                        ceiling=plan.get("conditional_upper", plan["upper"]))
        compare(old, dict(identity, schema="larch3.propagation.v1", premise_sha256=a7), "A9 premise")
        compare(report, dict(identity, schema="larch3.disjoint.v1", premise_sha256=digest), "A10 identity")
        self.live = premises(ancestor, old, roots, self.n)
        self.modes = {}
        for mode in ("single", "limited", "pair", "split"):
            key = "focus" if mode == "single" else f"{mode}_focus"
            for seed in selection(report[key], self.live.keys()):
                check(seed not in self.modes, f"multiple modes at seed {seed}")
                self.modes[seed] = mode
        self.limit = report["probe_work"]
        check(type(self.limit) is int and 0 <= self.limit < 1 << 64, "invalid probe budget")
        check(self.limit or "limited" not in self.modes.values(), "unbounded limited sweep")
        check(not self.limit or {"limited", "pair"}.intersection(self.modes.values()),
              "unused probe budget")
        self.boxes = records(folder / "boxes.tsv", BOXES)
        self.trials = records(folder / "trials.tsv", TRIALS)
        self.visits = records(folder / "visits.tsv", VISITS)
        self.ledger = []
        self.proofs = self.box_id = 0

    def proof(self):
        self.proofs += 1
        return str(self.proofs)

    def box(self, seed, parent, need, ban, mass):
        self.box_id += 1
        label = f"seed {seed} box {self.box_id}"
        row = next(self.boxes, None)
        check(row is not None and constraints(row, self.n) == (need, ban), f"wrong masks at {label}")
        p = self.panel.profile(need, ban)
        compare(row, dict(id=str(self.box_id), seed=str(seed), parent=str(parent), mass=str(mass),
                          arity=str(p.arity), types=str(p.types), max_cells=str(p.max_cells),
                          proof=self.proof()), label)
        check(row["rejected"] in ("0", "1"), f"invalid price decision at {label}")
        if not self.scored:
            compare(row, dict(score="-", trees="-"), label)
        return Box(self.box_id, need, ban, mass, p.max_cells, row["rejected"] == "1")

    def trial(self, parent, index, first, second):
        label = f"box {parent.index} trial {index}"
        row = next(self.trials, None)
        check(row is not None, f"missing {label}")
        a, b = first[0], second[0] if second else None
        compare(row, dict(parent=str(parent.index), test=str(index), first_site=str(a.site),
                          first_states=str(a.states), first_mask=f"{a.mask:x}",
                          second_site=str(b.site) if b else "0", second_states=str(b.states) if b else "0",
                          second_mask=f"{b.mask:x}" if b else "-"), label)
        sizes = cell_counts(self.n, parent, first, second)
        check(min(sizes) >= 0 and sum(sizes) == parent.mass, f"wrong coverage at {label}")
        flags = number(row["rejected"])
        work = number(row["work"])
        check(flags < 16 and work > 0, f"invalid trial data at {label}")
        for i, (cell, mass) in enumerate(zip(CELLS, sizes)):
            check(mass or not flags >> i & 1, f"empty cell rejected at {label}")
            compare(row, {cell + "_mass": str(mass), cell + "_proof": self.proof() if mass else "0"}, label)
        return work, cuts(first, second, flags)

    def seed(self, seed, need, ban, mass, clauses):
        mode = self.modes.get(seed, "carry")
        label = f"seed {seed}"
        old = [self.box(seed, 0, *x) for x in partition(self.n, need, ban, mass, clauses)]
        inherited = sum(b.mass for b in old)
        rejected = sum(b.mass for b in old if b.rejected)
        live = [b for b in old if not b.rejected]
        parent = max(live, key=lambda b: b.mass) if mode != "carry" and live else None
        choices = ranked(self.n, self.menu, parent) if parent else []
        limit = self.limit if mode in ("limited", "pair") else 0
        tests = work = stopped = 0
        fresh = set()
        for first, second in probes(choices, mode):
            if limit and work >= limit:
                stopped = 1
                break
            tests += 1
            cost, failures = self.trial(parent, tests, first, second)
            work += cost
            if mode != "split":
                fresh.update(failures)

        # A forced intersection can be empty, in which case it consumes
        # its parent without producing any child. An explicit split always
        # produces two children, independently of the trial decisions.
        children = []
        removed = 0
        if fresh or (mode == "split" and choices):
            if mode == "split":
                q, yes = choices[0]
                parts = [(parent.need | {q.mask}, parent.ban, yes),
                         (parent.need, parent.ban | {q.mask}, parent.mass - yes)]
                check(all(count(self.n, a, b) == m for a, b, m in parts), f"noncomplementary {label}")
            else:
                parts = partition(self.n, parent.need, parent.ban, parent.mass, fresh)
                removed = parent.mass - sum(m for _, _, m in parts)
                check(removed > 0, f"ineffective clauses at {label}")
            children = [self.box(seed, parent.index, *x) for x in parts]
            live.remove(parent)
            live.extend(b for b in children if not b.rejected)
        dropped = sum(b.mass for b in children if b.rejected)
        remaining = sum(b.mass for b in live)
        check(inherited == rejected + removed + dropped + remaining, f"unaccounted mass at {label}")
        row = next(self.visits, None)
        check(row is not None, f"missing visit at {label}")
        visit = dict(seed=seed, initial=mass, clauses=len(clauses), boxes=len(old), inherited=inherited,
                     parent=parent.index if parent else 0, mode=mode, questions=len(choices),
                     tests=tests, work=work, stopped=stopped, final=len(children),
                     open=len(live), residual=remaining)
        compare(row, {k: str(v) for k, v in visit.items()}, label)
        self.ledger.append(dict(visit, inherited_removed=mass - inherited, rejected=rejected,
                                fresh_clauses=len(fresh), fresh_removed=removed, children_rejected=dropped,
                                max_cells=max((b.cells for b in live), default=0)))

    def verify(self):
        for seed in sorted(self.live):
            self.seed(seed, *self.live[seed])
        for stream in (self.visits, self.boxes, self.trials):
            check(next(stream, None) is None, "surplus disjoint records")

        def total(key):
            return sum(r[key] for r in self.ledger)

        largest = max((r["max_cells"] for r in self.ledger), default=0)
        live = total("open")
        compare(self.report, dict(roots=len(self.live), clauses=total("clauses"), open=live,
                                  boxes=self.box_id, tests=total("tests"), proofs=self.proofs + bool(live),
                                  initial=str(total("initial")), inherited=str(total("inherited")),
                                  residual=str(total("residual")), max_cells=str(largest)), "A10 summary")


def audit(archive, prior, ancestor, current, case, output):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    replay = Audit(archive, prior, ancestor / name, current / name, case)
    replay.verify()
    if output:
        output.mkdir(parents=True, exist_ok=True)
        with (output / f"{case}-boxes.tsv").open("w") as stream:
            writer = csv.DictWriter(stream, fieldnames=LEDGER, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(replay.ledger)
    keys = ("roots", "clauses", "boxes", "tests", "proofs", "open")
    print(case, "verified", *(f"{k}={replay.report[k]}" for k in keys), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("a7", type=Path)
    parser.add_argument("a9", type=Path)
    parser.add_argument("a10", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.a9, args.a10, case, args.output)


if __name__ == "__main__":
    main()
