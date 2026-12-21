#!/usr/bin/env python3
"""Replay A11 continuation of the pinned, disjoint A10 terminal families.

Run python3 -B tests/topology_family/resumed.py R21_ARCHIVE A7_RUN A10_RUN A11_RUN
[--case d2] [--output DIR]. Each <case>-resumed.tsv links the input A10 box
and original A7 seed to its exact mass ledger, rank sweep and work schedule.
The measured setup, finish and individual trial costs are premises. Rebuild
the allowance, stopping point, carry or debt and exact surviving families.
Pricing proofs, local diagnostics and optimal controls have separate audits.
"""

import argparse
import csv
from collections import Counter
from hashlib import sha256
from itertools import combinations, tee
from pathlib import Path

from box_prices import stage_map
from boxes import BOXES, TRIALS, VISITS, Audit, constraints, partition, probes, ranked
from grammar import PUBLICATION
from joint import read
from optimal import check
from pair_residual import count, natural
from profiles import CASES, compare
from projections import records
from propagate import CELLS, selection
from questions import families
from target import number


PINS = ("RESULT.json", "disjoint.json", "boxes.tsv", "trials.tsv", "visits.tsv",
        "best.tsv", "variants.tsv", "common.tsv")
SCHEDULE = "box seed mode allowance setup trials finish spent carry debt closed".split()
LEDGER = SCHEDULE + ("local initial rejected parent questions tests stopped fresh_clauses final "
                     "fresh_removed children_rejected open residual max_cells").split()


def checked_digest(folder, files, manifest, label):
    """Verify each member of an ordered premise before returning its aggregate digest."""
    published = {}
    for line in manifest.read_text().splitlines():
        digest, name = line.split()
        published[name] = digest
    aggregate = sha256()
    for name in files:
        item = sha256()
        with (folder / name).open("rb") as stream:
            for chunk in iter(lambda: stream.read(1 << 20), b""):
                aggregate.update(chunk)
                item.update(chunk)
        check(item.hexdigest() == published[f"{label}/{name}"], f"foreign {label}/{name}")
    return aggregate.hexdigest()


def pin(folder):
    """Check all eight A10 evidence files against the published fingerprints."""
    return checked_digest(folder, PINS, PUBLICATION / "benchmark-a10-b10.sha256", folder.name)


def terminals(folder):
    """Return surviving boxes in file order. Replaced parents may have zero children."""
    n = read(folder / "RESULT.json")["leaves"]
    report = read(folder / "disjoint.json")
    visits = {}
    for row in records(folder / "visits.tsv", VISITS):
        seed = number(row["seed"])
        check(seed not in visits, "duplicate visit")
        visits[seed] = row
    cuts = set()
    trials = Counter()
    for row in records(folder / "trials.tsv", TRIALS):
        parent = number(row["parent"])
        trials[parent] += 1
        check(number(row["test"]) == trials[parent], "trial order")
        if number(row["rejected"]):
            cuts.add(parent)

    # A split with a question always replaces its parent. A first-present
    # partition has no trials and replaces its parent iff it emits children.
    replaced = set(cuts)
    for row in visits.values():
        parent = number(row["parent"])
        check(number(row["tests"]) == trials[parent], "trial count")
        if (row["mode"] == "split" and trials[parent]) or (row["mode"] == "chain" and number(row["final"])):
            replaced.add(parent)
    survivors = {}
    domains = []
    sizes, opened, boxes, children = Counter(), Counter(), Counter(), Counter()
    targets = {}
    for i, row in enumerate(records(folder / "boxes.tsv", BOXES), 1):
        parent, seed = number(row["parent"]), number(row["seed"])
        check(number(row["id"]) == i and seed in visits and row["rejected"] in ("0", "1"),
              "unknown terminal source")
        if parent:
            check(parent in replaced and parent in targets and visits[seed]["parent"] == str(parent),
                  "child outside selected family")
            children[seed] += 1
        else:
            boxes[seed] += 1
            if visits[seed]["parent"] == str(i):
                check(row["rejected"] == "0", "rejected target")
                targets[i] = seed
        if i in replaced or row["rejected"] == "1":
            continue
        need, ban = constraints(row, n)
        size = natural(row["mass"])
        check(size == count(n, need, ban) > 0, f"invalid terminal mass at box {i}")
        survivors[i] = row
        domains.append((need, ban))
        sizes[seed] += size
        opened[seed] += 1

    check(trials.keys() <= targets.keys(), "trial on unselected family")
    for seed, row in visits.items():
        parent = number(row["parent"])
        check(not parent or targets.get(parent) == seed, "missing selected parent")
        compare(row, dict(boxes=str(boxes[seed]), final=str(children[seed]), open=str(opened[seed]),
                          residual=str(sizes[seed])), f"visit {seed}")
    for (a, b), (x, y) in combinations(domains, 2):
        check(a & y or b & x, "terminal families lack a separating decision")
    total = sum(boxes.values()) + sum(children.values())
    compare(report, dict(roots=len(visits), tests=sum(trials.values()), boxes=total,
                         open=len(survivors), residual=str(sum(sizes.values()))), "terminal summary")
    return survivors


def live(folder):
    """Return the A10 premise digest and a mapping from live A10 IDs to raw box rows."""
    return pin(folder), terminals(folder)


def priorities(text, sites):
    check(type(text) is str, "expected priority list")
    result = {}
    for token in text.split(",") if text else ():
        parts = token.split("/")
        check(len(parts) == 2, "expected site/states")
        site, states = map(number, parts)
        check(0 < site <= sites and 0 < states < 15 and (site, states) not in result, "invalid priority")
        result[site, states] = len(result)
    return result


def ordered(choices, mode, priority):
    """Preserve balanced ranks within both pair tiers and on every split."""
    def rank(choice):
        q, _ = choice
        return priority.get((q.site, q.states), len(priority))

    if mode == "pair" and priority:
        for preferred in (True, False):
            for a, b in probes(choices, mode):
                if (min(rank(a), rank(b)) < len(priority)) == preferred:
                    yield a, b
    else:
        if mode in ("single", "limited"):
            choices = sorted(choices, key=rank)
        yield from probes(choices, mode)


class Continuation(Audit):
    """Reuse the A10 exact box, trial and aggregate checks with an A11 scheduler."""

    premise = staticmethod(live)
    input_schema = "larch3.disjoint.v1"
    output_schema = "larch3.continuation.v1"

    def __init__(self, archive, prior, ancestor, folder, case):
        digest, roots = self.premise(ancestor)
        old = read(ancestor / "disjoint.json")
        plan, self.panel, _, self.menu, _ = families(archive, prior, case, old["partitioned"])
        self.n = self.panel.n
        self.report = report = read(folder / "disjoint.json")
        identity = dict(source_sha256=plan["source_sha256"], conditional="conditional_upper" in plan,
                        ceiling=plan.get("conditional_upper", plan["upper"]))
        compare(old, dict(identity, schema=self.input_schema), "input identity")
        compare(report, dict(identity, schema=self.output_schema, premise_sha256=digest,
                             initial=old["residual"], inherited=old["residual"], clauses=0),
                "continuation identity")
        self.live = {i: (row,) for i, row in roots.items()}
        self.modes = stage_map(report, roots.keys())
        self.local = selection(report["local_focus"], roots.keys())
        self.priority = priorities(report["priority"], plan["sites"])
        self.limit = report["probe_work"]
        self.scored = report["partitioned"]
        self.early = report["early_stop"]
        self.recycle = report["recycle"]
        check(all(type(x) is bool for x in (self.scored, self.early, self.recycle)), "nonboolean switch")
        check(type(self.limit) is int and 0 <= self.limit < 1 << 64, "invalid probe budget")
        check(self.limit or "limited" not in self.modes.values(), "unbounded limited sweep")
        check(not self.limit or {"limited", "pair"}.intersection(self.modes.values()), "unused probe budget")
        check(not self.recycle or (self.early and self.limit), "invalid recycling policy")
        self.schedule = records(folder / "schedule.tsv", SCHEDULE)
        self.visits = records(folder / "visits.tsv", VISITS)
        self.boxes = records(folder / "boxes.tsv", BOXES)
        self.trials, self.traces = tee(records(folder / "trials.tsv", TRIALS))
        self.ledger = []
        self.proofs = self.box_id = self.balance = 0

    def sweep(self, root, choices, mode, budget):
        tests = work = stopped = closed = 0
        fresh = set()
        for first, second in ordered(choices, mode, self.priority):
            if budget is not None and work >= budget:
                stopped = 1
                break
            tests += 1
            cost, failures = self.trial(root, tests, first, second)
            work += cost
            if mode != "split":
                fresh.update(failures)
            # Audit.trial has just checked the four cell masses and proof
            # IDs. Empty intersections require no rejection receipt.
            trial = next(self.traces)
            nonempty = sum(1 << i for i, key in enumerate(CELLS) if trial[key + "_mass"] != "0")
            if number(trial["rejected"]) == nonempty:
                closed = 1
                if self.early:
                    break
        return tests, work, stopped, closed, fresh

    def choices(self, root, mode):
        return ranked(self.n, self.menu, root)

    def probe(self, box, root, choices, mode, setup, finish):
        # A negative balance can consume more than the next credit.
        # Clamp only the usable allowance. Keep the outstanding debt.
        budgeted = self.limit and mode in ("limited", "pair")
        allowance = max(0, self.limit + self.balance) if budgeted else 0
        budget = allowance - setup if budgeted else None
        outcome = self.sweep(root, choices, mode, budget)
        if budgeted and self.recycle:
            self.balance += self.limit - setup - outcome[1] - finish
        return allowance, outcome

    def replacement(self, box, root, mode, choices, fresh):
        need, ban, mass = root.need, root.ban, root.mass
        if mode == "split" and choices:
            q, yes = choices[0]
            parts = [(need | {q.mask}, ban, yes), (need, ban | {q.mask}, mass - yes)]
            check(all(count(self.n, a, b) == m for a, b, m in parts), f"noncomplementary split at box {box}")
        elif fresh:
            parts = partition(self.n, need, ban, mass, fresh)
            check(sum(m for _, _, m in parts) < mass, f"ineffective clauses at box {box}")
        else:
            parts = None
        return parts

    def seed(self, box, source):
        mode = self.modes.get(box, "carry")
        label = f"input box {box}"
        schedule = next(self.schedule, None)
        check(schedule is not None, f"missing schedule at {label}")
        setup, finish = (number(schedule[k]) for k in ("setup", "finish"))
        need, ban = constraints(source, self.n)
        mass = natural(source["mass"])
        root = self.box(box, 0, need, ban, mass)
        selected = mode != "carry" and not root.rejected
        choices = self.choices(root, mode) if selected else []
        check(bool(setup) == bool(finish) == selected, f"unexpected setup or finish charge at {label}")
        allowance, outcome = self.probe(box, root, choices, mode, setup, finish)
        tests, work, stopped, closed, fresh = outcome
        spent = setup + work + finish
        check(max(allowance, spent, abs(self.balance)) < 1 << 64, f"schedule overflow at {label}")
        timing = dict(box=box, seed=number(source["seed"]), mode=mode, setup=setup, trials=work,
                      finish=finish, spent=spent, allowance=allowance, carry=max(0, self.balance),
                      debt=max(0, -self.balance), closed=closed)
        compare(schedule, {k: str(v) for k, v in timing.items()}, label)

        parts = self.replacement(box, root, mode, choices, fresh)
        # An empty replacement eliminates its parent entirely. With no
        # replacement, the original box survives unless its price failed.
        children = [self.box(box, root.index, *x) for x in parts or ()]
        candidates = [root] if parts is None else children
        retained = [b for b in candidates if not b.rejected]
        residual = sum(b.mass for b in retained)
        removed = mass - sum(b.mass for b in candidates)
        dropped = sum(b.mass for b in children if b.rejected)
        rejected = mass if root.rejected else 0
        check(mass == rejected + removed + dropped + residual, f"incomplete coverage at {label}")
        check(not closed or not retained, f"mass after closure at {label}")
        visit = dict(seed=box, initial=mass, clauses=0, boxes=1, inherited=mass,
                     parent=root.index if selected else 0, mode=mode, questions=len(choices),
                     tests=tests, work=work, stopped=stopped, final=len(children),
                     open=len(retained), residual=residual)
        row = next(self.visits, None)
        check(row is not None, f"missing visit at {label}")
        compare(row, {k: str(v) for k, v in visit.items()}, label)
        self.ledger.append(dict(visit, **timing, local=int(box in self.local),
                                rejected=rejected, fresh_clauses=len(fresh),
                                fresh_removed=removed, children_rejected=dropped,
                                max_cells=max((b.cells for b in retained), default=0)))

    def verify(self):
        super().verify()
        check(next(self.schedule, None) is None, "surplus schedule rows")


def audit(archive, prior, ancestor, current, case, output):
    name = "target-d10" if case == "d10" else f"plan-{case}"
    replay = Continuation(archive, prior, ancestor / name, current / name, case)
    replay.verify()
    if output:
        output.mkdir(parents=True, exist_ok=True)
        with (output / f"{case}-resumed.tsv").open("w") as stream:
            writer = csv.DictWriter(stream, fieldnames=LEDGER, delimiter="\t", lineterminator="\n",
                                    extrasaction="ignore")
            writer.writeheader()
            writer.writerows(replay.ledger)
    keys = ("roots", "boxes", "tests", "proofs", "open")
    print(case, "verified", *(f"{k}={replay.report[k]}" for k in keys),
          f"closed={sum(r['closed'] for r in replay.ledger)}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("a7", type=Path)
    parser.add_argument("a10", type=Path)
    parser.add_argument("a11", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.a10, args.a11, case, args.output)


if __name__ == "__main__":
    main()
