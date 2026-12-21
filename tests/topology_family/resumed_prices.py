#!/usr/bin/env python3
"""Check A11 through A13 winning witnesses and exact mode choices on resumed boxes.

Run python3 -B tests/topology_family/resumed_prices.py R21_ARCHIVE A7_RUN
PRIOR_RUN CURRENT_RUN [--continued | --a13] [--case d2] [--output DIR]. By default
check A11 against A10. Use --continued for A12 or --a13 for A13, including
the protected and extra trial costs. For each inherited root, compare all
four mode fractions and both winning price components with its pinned source.
For new proofs only the chosen mode has a witness. Use resumed.py or continued.py
alongside this audit to check trial ranking, work allowances and disjoint coverage.
"""

import argparse
import json
from pathlib import Path

from best import COMMON, VARIANTS, common_price, ratio, select
from box_prices import Replay, stage_map
from continued import add_generation_options, generations
from joint import read
from optimal import check
from pair_residual import natural
from profiles import CASES, compare, masks
from projections import records
from questions import families
from target import number
from wide import price_rows


def snapshots(folder, proof_ids):
    """Select by proof ID, which can differ from either generation's box ID."""
    wanted = set(proof_ids)
    check(len(wanted) == len(proof_ids), "repeated inherited proof reference")
    values = {}
    raw = price_rows(folder / "best.tsv")
    variants = records(folder / "variants.tsv", VARIANTS)
    for i, (row, variant) in enumerate(zip(raw, variants, strict=True), 1):
        if i not in wanted:
            continue
        winner, modes, _ = select(variant, row, i)
        direct = ratio(tuple(map(number, row[5:7])))
        packed = ratio(tuple(map(number, row[7:9])))
        check(row[9] == "0" and not modes[winner][0], "inherited price rejected a live box")
        values[i] = dict(winner=winner, modes=modes, direct=direct, packed=packed)
    check(values.keys() == wanted, "missing inherited price")
    return values


def compare_inherited(prior, current, proofs):
    old = snapshots(prior, [a for _, a, _ in proofs])
    new = snapshots(current, [b for _, _, b in proofs])
    for seed, a, b in proofs:
        compare(new[b], old[a], f"inherited box {seed}")
    return len(proofs)


class Continuation(Replay):
    def __init__(self, archive, before, current, case, menu, report, passes=None):
        super().__init__(archive, before, current, case, menu)
        self.proofs = []
        self.early = report["early_stop"]
        self.budget = report["probe_work"]
        self.passes = passes
        self.reserve = report["reserve_tests"] if passes is not None else 0
        check(type(self.early) is bool and type(self.budget) is int and
              0 <= self.budget < 1 << 64, "invalid price policy")
        check(type(self.reserve) is int and 0 <= self.reserve < 1 << 64, "invalid protected count")
        if self.reserve:
            check(self.early and self.budget and not report["recycle"] and report["limited_focus"] and
                  not any(report[k] for k in ("pair_focus", "focus", "split_focus")),
                  "invalid protected price policy")

    def check_passes(self, visit, schedule, first, first_work):
        row = next(self.passes, None)
        check(row is not None, "missing trial passes")
        compare(row, dict(box=visit["seed"], first=str(first), first_work=str(first_work),
                          extra=str(number(visit["tests"]) - first),
                          extra_work=str(number(visit["work"]) - first_work)), "pricing passes")
        setup = number(schedule["setup"])
        check(number(row["menu"]) + number(row["order"]) == setup, "trial setup mismatch")
        if self.reserve and visit["mode"] == "limited":
            # The protected prefix was already priced before the extra allowance
            # was assigned. Only the remaining trial costs compete for that share.
            share = number(row["share"])
            if first == number(visit["questions"]) or (schedule["closed"] == "1" and row["extra"] == "0"):
                check(share == 0, "protected prefix left no untested prices")
            check(number(schedule["allowance"]) == setup + first_work + share,
                  "extra price allowance mismatch")
        else:
            check(row["share"] == "0", "extra allowance outside protected sweep")

    def sweep(self, root, visit, schedule, mode):
        """Check each nonempty trial cell and detect complete exclusions."""
        tests = number(visit["tests"])
        available = number(visit["questions"])
        if mode == "carry":
            check(available == tests == 0, "questions on a carried box")
        maximum = (available * (available - 1) // 2 if mode == "pair" else
                   0 if mode == "chain" else
                   min(1, available) if mode == "split" else available)
        check(tests <= maximum, "too many trials")
        allowance = number(schedule["allowance"])
        setup = number(schedule["setup"])
        limited = bool(self.budget) and mode in ("limited", "pair")
        protected = min(self.reserve, maximum) if mode == "limited" else 0
        work = first_work = 0
        closed = False
        replace = mode == "chain" and number(visit["seed"]) in self.chains
        marginals = {}
        start = self.audit.total.proofs
        flags = 0
        for index in range(1, tests + 1):
            check(not self.early or not closed, "trial after conclusive price")
            check(index <= protected or not limited or setup + work < allowance,
                  "trial after allowance exhausted")
            previous = self.audit.total.proofs, self.audit.total.rejected
            cost, flags = self.trial(root, mode, index, marginals)
            work += cost
            if index <= protected:
                first_work += cost
            # Empty cells have no proof. Every other cell must be rejected
            # for the trial to exclude the entire parent.
            priced = self.audit.total.proofs - previous[0]
            rejected = self.audit.total.rejected - previous[1]
            check(priced and rejected == flags.bit_count(), "inconsistent trial exclusions")
            closed |= rejected == priced
            replace |= bool(flags) or mode == "split"
        stopped = tests < maximum and not (self.early and closed)
        check(tests >= protected or closed, "missing protected price")
        check(not stopped or (limited and setup + work >= allowance), "unexplained trial cutoff")
        compare(visit, dict(stopped=str(int(stopped)), work=str(work)), "trial work")
        compare(schedule, dict(closed=str(int(closed)), trials=str(work)), "scheduled prices")
        if self.passes is not None:
            self.check_passes(visit, schedule, min(protected, tests), first_work)
        self.trial_count += tests
        self.trial_work += work
        if mode != "carry":
            self.selected.append(dict(seed=number(visit["seed"]), parent=root.index, mode=mode,
                                      tests=tests, proofs=self.audit.total.proofs - start,
                                      work=work, stopped=stopped, closed=closed))
        return replace, closed, marginals, flags

    def resume(self, seed, source, visit, schedule, mode):
        compare(schedule, dict(box=str(seed), seed=source["seed"], mode=mode), "schedule identity")
        compare(visit, dict(seed=str(seed), mode=mode, boxes="1", clauses="0",
                            initial=source["mass"], inherited=source["mass"]), "visit identity")
        expected = masks(source["required"], self.n) | {self.audit.full}
        banned = masks(source["forbidden"], self.n)
        root = self.box(seed, 0, expected, banned)
        check(root.need == expected and root.ban == banned and root.mass == natural(source["mass"]),
              "repriced root differs from inherited domain")
        check(not root.rejected and source["rejected"] == "0", "inconsistent inherited decision")
        self.proofs.append((seed, number(source["proof"]), self.audit.total.proofs))
        self.initial += root.mass
        parent = 0 if mode == "carry" else root.index
        check(number(visit["parent"]) == parent, "wrong target for trials")
        replace, closed, marginals, flags = self.sweep(root, visit, schedule, mode)

        final = number(visit["final"])
        if replace:
            children = [self.box(seed, root.index, root.need, root.ban) for _ in range(final)]
            if mode == "split":
                mask, = marginals
                check(len(children) == 2, "missing repriced split side")
                for child, bit in zip(children, (0, 2)):
                    need = root.need if bit else root.need | {mask}
                    ban = root.ban | {mask} if bit else root.ban
                    check(child.need == need and child.ban == ban and
                          child.rejected == bool(flags & (1 << bit)),
                          "repriced split changed domain or decision")
            else:
                check(not closed or not children, "children after complete exclusion")
            retained = [child for child in children if not child.rejected]
        else:
            check(not final, "children without a cut or split")
            retained = [root]
        mass = sum(b.mass for b in retained)
        check(mass <= root.mass and not (closed and mass), "inconsistent retained mass")
        compare(visit, dict(open=str(len(retained)), residual=str(mass)), "price survival")
        self.live += len(retained)
        self.residual += mass


def check_case(archive, a7, prior_run, current, case, continued=False, a13=False):
    folder = "target-d10" if case == "d10" else f"plan-{case}"
    before, after = a7 / folder, current / folder
    if continued or a13:
        import continued as inputs
        prior = inputs.source(prior_run, case, a13)
        digest, roots = inputs.live(prior, a13)
    else:
        import resumed as inputs
        prior = prior_run / folder
        digest, roots = inputs.live(prior)
    previous = read(prior / "disjoint.json")
    report = read(after / "disjoint.json")
    plan, _, _, questions, _ = families(archive, a7, case, previous["partitioned"])
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        data = (before / name).read_bytes()
        check(data == (prior / name).read_bytes() == (after / name).read_bytes(),
              f"changed pricing premise {name}")
    menu = {(q.site, q.states): q for q in questions}
    stages = stage_map(report, roots.keys())
    passes = records(after / "passes.tsv", inputs.PASSES) if continued or a13 else None
    replay = Continuation(archive, before, after, case, menu, report, passes)
    replay.chains = inputs.chain_hits(after, report, stages) if a13 else {}
    visits = records(after / "visits.tsv", inputs.VISITS)
    schedule = records(after / "schedule.tsv", inputs.SCHEDULE)
    for seed, source in roots.items():
        visit, item = next(visits, None), next(schedule, None)
        check(visit is not None and item is not None, f"missing resumed box {seed}")
        replay.resume(seed, source, visit, item, stages.get(seed, "carry"))
    for table in (visits, schedule, replay.boxes, replay.trials, passes):
        check(table is None or next(table, None) is None, "unreferenced continuation record")

    audit = replay.audit
    common = common_price(audit, before, after, menu) if replay.live else None
    audit.finish()
    inherited = compare_inherited(prior, after, replay.proofs)
    check(inherited == len(roots) == audit.stages["inherited"].proofs, "incomplete root price replay")
    check(str(replay.initial) == previous["residual"], "initial mass differs from prior survivors")
    schema = "larch3.continuation.v2" if continued or a13 else "larch3.continuation.v1"
    expected = dict(schema=schema, source_sha256=plan["source_sha256"],
                    ceiling=audit.pricing.target, conditional=case == "d10",
                    premise_sha256=digest, roots=len(roots), boxes=replay.box_count, clauses=0,
                    open=replay.live, initial=str(replay.initial), inherited=str(replay.initial),
                    residual=str(replay.residual), proofs=audit.total.proofs, tests=replay.trial_count,
                    pricing_work=audit.total.work)
    if common:
        for field in ("required", "forbidden", "mass", "rejected"):
            expected[f"common_{field}"] = common[field]
        check(replay.residual <= int(common["mass"]), "common price lost live mass")
        check(type(report["common_work"]) is int and report["common_work"] > 0,
              "invalid common-clade work")
    else:
        check(not any(k.startswith("common_") for k in report), "common price without survivors")
        check(next(records(after / "common.tsv", COMMON), None) is None, "unexpected common decision")
    compare(report, expected, "continuation pricing")
    matched = generations(continued, a13)[1] + "_prices_matched"
    return dict({matched: inherited}, case=case, target=audit.pricing.target, total=audit.total.report(),
                stages={k: v.report() for k, v in audit.stages.items()},
                trials=replay.trial_count, trial_work=replay.trial_work, selected=replay.selected,
                open=replay.live, residual=str(replay.residual), common=common)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("a7", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    add_generation_options(parser)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path,
                        help="write resumed-prices-CASE.json or continued-prices-CASE.json")
    args = parser.parse_args()
    prefix, old, _ = generations(args.continued, args.a13)
    matched = old + "_prices_matched"
    for case in [args.case] if args.case else CASES:
        result = check_case(args.archive, args.a7, args.prior, args.current, case, args.continued, args.a13)
        stats = result["total"]
        print(f"{case} {result[matched]} inherited prices matched, "
              f"{stats['proofs']} prices, {stats['rejected']} rejected, {stats['ties']} tied maxima, "
              f"{result['trials']} trials, {result['open']} live boxes", flush=True)
        if args.output:
            args.output.mkdir(parents=True, exist_ok=True)
            data = json.dumps(result, indent=2, sort_keys=True) + "\n"
            (args.output / f"{prefix}-prices-{case}.json").write_text(data)


if __name__ == "__main__":
    main()
