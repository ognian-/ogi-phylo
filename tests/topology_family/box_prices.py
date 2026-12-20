#!/usr/bin/env python3
"""Replay A10 price proofs for disjoint boxes, trial cells and common clades.

Run python3 -B tests/topology_family/box_prices.py R21_ARCHIVE A7_RUN A9_RUN
A10_RUN [--case d2] [--output DIR]. Use boxes.py alongside this audit for
the inherited partition, question ranking and repartitioning. Each winning
witness is checked from the observations and original certificate. Other
modes provide comparison fractions only, as in best.py.
"""

import argparse
import json
from dataclasses import dataclass
from pathlib import Path

import boxes
from best import Audit, COMMON, Summary, common_price
from joint import read
from optimal import check
from pair_residual import count, natural
from profiles import CASES, compare, masks
from projections import records
from propagate import CELLS, ROUNDS, selection
from questions import families
from target import number


@dataclass
class Box:
    index: int
    need: set
    ban: set
    mass: int
    rejected: bool


def question(row, prefix, menu):
    s, t = (number(row[f"{prefix}_{name}"]) for name in ("site", "states"))
    token = row[f"{prefix}_mask"]
    if s == 0:
        check(prefix == "second" and not t and token == "-", "invalid absent question")
        return None
    check((s, t) in menu, "unknown question coordinate or state subset")
    mask = menu[s, t].mask
    check(token == f"{mask:x}", "trial mask disagrees with literal observations")
    return mask


def stage_map(report, seeds):
    result = {}
    for mode, field in (("single", "focus"), ("pair", "pair_focus"),
                        ("limited", "limited_focus"), ("split", "split_focus")):
        for seed in selection(report[field], seeds):
            check(seed not in result, "overlapping focus lists")
            result[seed] = mode
    return result


class Replay:
    def __init__(self, archive, prior, current, case, menu):
        self.audit = Audit(archive, prior, current, case)
        self.audit.stages = {kind: Summary() for kind in
                             ("inherited", "single", "limited", "pair", "split", "child", "global")}
        self.n = self.audit.n
        self.menu = menu
        self.boxes = records(current / "boxes.tsv", boxes.BOXES)
        self.trials = records(current / "trials.tsv", boxes.TRIALS)
        self.box_count = self.initial = self.inherited = self.live = self.residual = 0
        self.trial_count = self.trial_work = 0
        self.selected = []

    def box(self, seed, parent, required, forbidden):
        row = next(self.boxes, None)
        self.box_count += 1
        check(row is not None, f"missing box {self.box_count}")
        compare(row, dict(id=str(self.box_count), seed=str(seed), parent=str(parent)), "box identity")
        need = masks(row["required"], self.n) | {self.audit.full}
        ban = masks(row["forbidden"], self.n)
        check(required <= need and forbidden <= ban, "box discarded inherited decisions")
        mass = natural(row["mass"])
        check(mass > 0 and mass == count(self.n, need, ban), "incorrect price domain mass")
        # A10 records a fresh proof even for a carry or a previously priced split.
        kind = "child" if parent else "inherited"
        _, rejected = self.audit.verify(kind, need, ban, row["proof"], number(row["rejected"]))
        return Box(self.box_count, need, ban, mass, rejected)

    def trial(self, parent, mode, index, marginals):
        row = next(self.trials, None)
        check(row is not None, f"missing trial {index} on box {parent.index}")
        compare(row, dict(parent=str(parent.index), test=str(index)), "trial identity")
        x, y = (question(row, key, self.menu) for key in ("first", "second"))
        check((mode == "pair") == (y is not None) and x != y, "wrong trial arity")
        need, ban = parent.need, parent.ban
        for mask in (x, y):
            if mask is not None and mask not in marginals:
                value = count(self.n, need | {mask}, ban)
                check(0 < value < parent.mass, "question lacks two nonempty branches")
                marginals[mask] = value

        # Use the joint and marginal counts to identify every nonempty
        # cell independently. An absent second question always answers yes.
        first = marginals[x]
        second = parent.mass if y is None else marginals[y]
        both = first if y is None else count(self.n, need | {x, y}, ban)
        sizes = both, first - both, second - both, parent.mass - first - second + both
        flags = number(row["rejected"])
        check(flags < 16, "invalid price rejection mask")
        before = self.audit.total.work
        for bit, (code, size) in enumerate(zip(CELLS, sizes)):
            check(str(size) == row[f"{code}_mass"] and size >= 0, "wrong trial cell mass")
            proof = row[f"{code}_proof"]
            reject = bool(flags & (1 << bit))
            if not size:
                check(proof == "0" and not reject, "price or rejection on empty cell")
                continue
            yes = {m for m, label in zip((x, y), code) if m is not None and label == "y"}
            no = {m for m, label in zip((x, y), code) if m is not None and label == "n"}
            self.audit.verify(mode, need | yes, ban | no, proof, reject)
        work = number(row["work"])
        check(work >= self.audit.total.work - before, "trial work omits a price")
        return work, flags

    def visit(self, source, visit, mode, budget):
        seed = number(source["seed"])
        compare(visit, dict(seed=str(seed), initial=source["kept"], mode=mode), "visit")
        self.initial += natural(visit["initial"])
        need = masks(source["required"], self.n) | {self.audit.full}
        ban = masks(source["forbidden"], self.n)
        inherited = [self.box(seed, 0, need, ban) for _ in range(number(visit["boxes"]))]
        mass = sum(b.mass for b in inherited)
        check(visit["inherited"] == str(mass) and mass <= int(source["kept"]), "wrong inherited mass")
        self.inherited += mass
        live = [b for b in inherited if not b.rejected]
        parent = max(live, key=lambda b: b.mass) if mode != "carry" and live else None
        check(number(visit["parent"]) == (parent.index if parent else 0), "wrong trial parent")
        tests = number(visit["tests"])
        work = 0
        replace = False
        if parent:
            available = number(visit["questions"])
            limit = budget if mode in ("pair", "limited") else 0
            if mode == "limited":
                check(limit > 0, "missing limited probe budget")
            maximum = (available * (available - 1) // 2 if mode == "pair" else
                       min(1, available) if mode == "split" else available)
            check(tests <= maximum, "too many trial prices")
            marginals = {}
            start = self.audit.total.proofs
            for index in range(1, tests + 1):
                check(not limit or work < limit, "trial after exhausting probe budget")
                cost, flags = self.trial(parent, mode, index, marginals)
                work += cost
                replace |= bool(flags) or mode == "split"
            stopped = tests < maximum
            check(not stopped or (limit and work >= limit), "probe budget did not justify stopping")
            check(number(visit["stopped"]) == stopped, "wrong probe cutoff")
            self.selected.append(dict(seed=seed, parent=parent.index, mode=mode, tests=tests,
                                      proofs=self.audit.total.proofs - start, work=work, stopped=stopped))
        else:
            check(not tests and visit["questions"] == visit["stopped"] == "0",
                  "trials without a parent")
        check(number(visit["work"]) == work, "incorrect trial work total")
        self.trial_work += work
        self.trial_count += tests

        # Never charge both parent and child mass. When every remaining
        # branch is excluded, replacement may leave no new boxes at all.
        final = number(visit["final"])
        if replace:
            live.remove(parent)
            children = [self.box(seed, parent.index, parent.need, parent.ban) for _ in range(final)]
            if mode == "split":
                # The two complementary trials receive independent proof IDs
                # when they become boxes. Their decisions must agree.
                mask, = marginals
                check(len(children) == 2, "split must reprice both sides")
                for child, bit in zip(children, (0, 2)):
                    extension = child.need if bit == 0 else child.ban
                    check(mask in extension and child.rejected == bool(flags & (1 << bit)),
                          "split child disagrees with trial")
                check(sum(b.mass for b in children) == parent.mass, "incomplete split")
            else:
                check(sum(b.mass for b in children) < parent.mass, "rejected trial removed no mass")
            live.extend(b for b in children if not b.rejected)
        else:
            check(not final, "new box without split or rejection")
        residual = sum(b.mass for b in live)
        compare(visit, dict(open=str(len(live)), residual=str(residual)), "retained price domains")
        self.live += len(live)
        self.residual += residual


def check_case(archive, a7, a9, current, case):
    folder = "target-d10" if case == "d10" else f"plan-{case}"
    before, prior, after = a7 / folder, a9 / folder, current / folder
    digest = boxes.pin(prior)
    previous = read(prior / "propagation.json")
    report = read(after / "disjoint.json")
    check(type(report["partitioned"]) is bool, "invalid terminal mode")
    plan, _, _, questions, original = families(archive, a7, case, previous["partitioned"])
    compare(previous, dict(source_sha256=plan["source_sha256"], premise_sha256=original), "A9 input")
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        check((before / name).read_bytes() == (after / name).read_bytes(), f"changed A7 {name}")

    seeds = {number(row["seed"]): row for row in records(prior / "rounds.tsv", ROUNDS)
             if row["status"] in ("fixed", "carried")}
    check(len(seeds) == previous["open"], "incomplete A9 live list")
    stages = stage_map(report, seeds.keys())
    budget = report["probe_work"]
    check(type(budget) is int and 0 <= budget < 1 << 64, "invalid trial budget")
    check(budget or "limited" not in stages.values(), "unbounded limited sweep")
    menu = {(q.site, q.states): q for q in questions}
    replay = Replay(archive, before, after, case, menu)
    visits = records(after / "visits.tsv", boxes.VISITS)
    for seed, source in seeds.items():
        visit = next(visits, None)
        check(visit is not None, f"missing visit to seed {seed}")
        replay.visit(source, visit, stages.get(seed, "carry"), budget)
    for table in (visits, replay.boxes, replay.trials):
        check(next(table, None) is None, "unreferenced visits, boxes or trials")

    audit = replay.audit
    common = common_price(audit, before, after, menu) if replay.live else None
    audit.finish()
    expected = dict(schema="larch3.disjoint.v1", source_sha256=plan["source_sha256"],
                    ceiling=audit.pricing.target, conditional=case == "d10",
                    premise_sha256=digest, roots=len(seeds), boxes=replay.box_count,
                    open=replay.live, initial=str(replay.initial), inherited=str(replay.inherited),
                    residual=str(replay.residual), proofs=audit.total.proofs, tests=replay.trial_count,
                    pricing_work=audit.total.work)
    check(expected["initial"] == previous["residual"], "missing A9 refinements")
    if common:
        for field in ("required", "forbidden", "mass", "rejected"):
            expected[f"common_{field}"] = common[field]
        check(replay.residual <= int(common["mass"]), "common price lost live mass")
        check(type(report["common_work"]) is int and report["common_work"] > 0,
              "invalid common-clade work")
    else:
        check(not any(k.startswith("common_") for k in report), "common price without survivors")
        check(next(records(after / "common.tsv", COMMON), None) is None, "unexpected common decision")
    compare(report, expected, "disjoint pricing")
    return dict(case=case, target=audit.pricing.target, total=audit.total.report(),
                stages={stage: counts.report() for stage, counts in audit.stages.items()},
                trials=replay.trial_count, trial_work=replay.trial_work, selected=replay.selected,
                open=replay.live, residual=str(replay.residual), common=common)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("a7", type=Path)
    parser.add_argument("a9", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path, help="write box-prices-CASE.json for each audited case")
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        result = check_case(args.archive, args.a7, args.a9, args.current, case)
        stats = result["total"]
        print(f"{case} {stats['proofs']} prices, {stats['rejected']} rejected, "
              f"{stats['ties']} tied maxima, {result['trials']} trials, {result['open']} live boxes",
              flush=True)
        if args.output:
            args.output.mkdir(parents=True, exist_ok=True)
            data = json.dumps(result, indent=2, sort_keys=True) + "\n"
            (args.output / f"box-prices-{case}.json").write_text(data)


if __name__ == "__main__":
    main()
