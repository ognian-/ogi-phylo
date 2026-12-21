#!/usr/bin/env python3
"""Replay counts, question ordering and two-pass scheduling on verified families.

Run python3 -B tests/topology_family/continued.py R21_ARCHIVE A7_RUN PRIOR_RUN CURRENT_RUN
[--case d2] [--a13] --output DIR. Default checks A12 against A11, --a13
checks A13 against A12. Each <case>-continued.tsv links the input box to
the original A7 seed. Costs for menu construction, ranking, individual
trials and finishing are measured inputs. Rebuild both pass boundaries,
budget balances and retained counts. Other audits check the bound receipts,
local diagnostics and optimal controls.
"""

import argparse
import csv
from pathlib import Path

import resumed
from boxes import BOXES, TRIALS, VISITS
from grammar import PUBLICATION
from joint import read
from optimal import check
from pair_residual import count
from profiles import CASES, compare
from projections import records
from propagate import CELLS
from resumed import SCHEDULE, checked_digest, terminals
from target import number


PINS = resumed.PINS + ("schedule.tsv", "local.tsv")
A12_PINS = PINS + ("passes.tsv", "conditional.tsv", "inside.tsv")
V1 = "larch3.continuation.v1"
V2 = "larch3.continuation.v2"
PASSES = "box menu order first first_work available deficit share extra extra_work".split()
ABSENCE = ("box questions prefix last_site last_states minimum maximum rejected winner "
           "n0 d0 n1 d1 n2 d2 n3 d3 work").split()


def add_generation_options(parser):
    """Keep A11 and A12 audit commands valid, requiring explicit opt-in to A13."""
    opts = parser.add_mutually_exclusive_group()
    opts.add_argument("--continued", action="store_true", help="check A12 against pinned A11")
    opts.add_argument("--a13", action="store_true", help="check A13 against pinned A12")


def generations(continued, a13):
    """Return filename prefix and the exact names of predecessor and current ledgers."""
    if a13:
        return "continued", "a12", "a13"
    return ("continued", "a11", "a12") if continued else ("resumed", "a10", "a11")


def source(prior, case, a13=False):
    if case == "d2":
        return prior / ("joint" if a13 else "full") / "plan-d2"
    if case == "d10":
        return prior / ("fixed" if a13 else "early") / "target-d10"
    return prior / f"plan-{case}"


def pin(folder, a13=False):
    case = folder.name.split("-")[-1]
    label = source(Path(), case, a13)
    if a13:
        return checked_digest(folder, A12_PINS, PUBLICATION / "benchmark-a12-b12.sha256", label)
    return checked_digest(folder, PINS, PUBLICATION / "benchmark-a11-b11.sha256", label)


def live(folder, a13=False):
    """Keep distinct box IDs while tracing their immediately prior IDs to A7 seeds."""
    digest = pin(folder, a13)
    report = read(folder / "disjoint.json")
    check(report["schema"] == (V2 if a13 else V1), "wrong continuation premise")
    origins = {}
    for row, visit in zip(records(folder / "schedule.tsv", SCHEDULE),
                          records(folder / "visits.tsv", VISITS), strict=True):
        box = number(row["box"])
        check(box not in origins and number(row["seed"]) > 0 and visit["seed"] == row["box"] and
              visit["mode"] == row["mode"], "invalid input origin")
        origins[box] = row["seed"]
    roots = terminals(folder)
    for row in roots.values():
        row["seed"] = origins[number(row["seed"])]
    return digest, roots


def protected(folder, roots, targets, reserve):
    """Derive the protected prefixes without consulting passes.tsv.

    Use reported question counts and rejection flags provisionally here.
    The main replay checks the entire menu, each trial and every nonempty
    answer in serialization order, including all of these prefixes.
    """
    prefixes = {}
    trials = records(folder / "trials.tsv", TRIALS)
    schedules = records(folder / "schedule.tsv", SCHEDULE)
    visits = records(folder / "visits.tsv", VISITS)
    for box, schedule, visit in zip(roots, schedules, visits, strict=True):
        check(schedule["box"] == visit["seed"] == str(box), "unexpected first-pass order")
        n = number(visit["questions"])
        first = cost = 0
        closed = False
        for i in range(number(visit["tests"])):
            row = next(trials, None)
            check(row is not None and row["parent"] == visit["parent"] and row["test"] == str(i + 1),
                  f"missing protected trial at box {box}")
            if first < reserve and not closed:
                first += 1
                cost += number(row["work"])
                nonempty = sum(1 << k for k, cell in enumerate(CELLS) if row[cell + "_mass"] != "0")
                closed = number(row["rejected"]) == nonempty
        if box in targets:
            check(closed or first == min(reserve, n), f"incomplete protected prefix at box {box}")
            prefixes[box] = (number(schedule["setup"]), first, cost, not closed and first < n)
        else:
            check(not first and not n, f"unrequested protected target {box}")
    check(next(trials, None) is None and prefixes.keys() == targets, "unexpected first-pass scope")
    return prefixes


CHART = "balanced_site balanced_states balanced_max balanced_min chart_site chart_states chart_max chart_min".split()
LEDGER = resumed.LEDGER + PASSES[1:] + CHART


class Audit(resumed.Continuation):
    premise = staticmethod(live)
    input_schema = V1
    output_schema = V2

    def __init__(self, archive, prior, ancestor, folder, case):
        super().__init__(archive, prior, ancestor, folder, case)
        self.passes = records(folder / "passes.tsv", PASSES)
        self.chart = self.report["chart_split"]
        self.reserve = self.report["reserve_tests"]
        check(type(self.chart) is bool and (not self.chart or "split" in self.modes.values()),
              "chart ordering requires a split")
        check(type(self.reserve) is int and 0 <= self.reserve < 1 << 64, "invalid reserve")
        if self.reserve:
            check(self.early and not self.recycle and self.limit and set(self.modes.values()) == {"limited"},
                  "invalid protected schedule")
            self.prefixes = protected(folder, self.live, self.modes.keys(), self.reserve)
            self.eligible = sum(eligible for _, _, _, eligible in self.prefixes.values())
            credit = len(self.prefixes) * self.limit
            check(credit < 1 << 64, "protected credit overflow")
            self.balance = credit - sum(setup + work for setup, _, work, _ in self.prefixes.values())

    def choices(self, root, mode):
        choices = super().choices(root, mode)
        if mode != "split" or not choices:
            return choices

        # The input order already breaks ties by balance, site and states.
        # Evaluate both unpriced children before applying any trial cut.
        def cells(choice):
            q, _ = choice
            yes = self.panel.profile(root.need | {q.mask}, root.ban).max_cells
            no = self.panel.profile(root.need, root.ban | {q.mask}).max_cells
            return max(yes, no), min(yes, no)

        profiles = {c: cells(c) for c in choices}
        by_chart = sorted(choices, key=profiles.get)
        for label, (q, yes) in (("balanced", choices[0]), ("chart", by_chart[0])):
            high, low = profiles[q, yes]
            self.details.update({label + "_site": q.site, label + "_states": q.states,
                                 label + "_max": high, label + "_min": low})
        return by_chart if self.chart else choices

    def probe(self, box, root, choices, mode, setup, finish):
        row = next(self.passes, None)
        label = f"passes at input box {box}"
        check(row is not None, f"missing {label}")
        menu, order = number(row["menu"]), number(row["order"])
        check(menu + order == setup and (not choices or menu and order), f"invalid setup at {label}")
        first = cost = share = before = 0
        if self.reserve:
            before = self.balance
            budget = None
            allowance = 0
            if mode == "limited":
                measured, first, cost, eligible = self.prefixes[box]
                check(measured == setup, f"changed menu cost at {label}")
                if eligible:
                    share = max(0, before) // self.eligible
                    self.eligible -= 1
                # Every test has positive cost. Crediting the exact cost of
                # this prefix admits every protected test, even in debt.
                budget = cost + share
                allowance = setup + budget
            outcome = self.sweep(root, choices, mode, budget)
            tests, work, _, _, _ = outcome
            check(tests >= first and work >= cost, f"missing protected work at {label}")
            self.balance -= work - cost + finish
        else:
            allowance, outcome = super().probe(box, root, choices, mode, setup, finish)
            tests, work, _, _, _ = outcome
        result = dict(box=box, menu=menu, order=order, first=first, first_work=cost,
                      available=max(0, before), deficit=max(0, -before), share=share,
                      extra=tests - first, extra_work=work - cost)
        compare(row, {k: str(v) for k, v in result.items()}, label)
        self.details.update(result)
        return allowance, outcome

    def seed(self, box, source):
        self.details = dict.fromkeys(CHART, "-")
        super().seed(box, source)
        self.ledger[-1].update(self.details)

    def verify(self):
        super().verify()
        check(next(self.passes, None) is None, "surplus passes")
        if self.reserve:
            spent = sum(row["spent"] for row in self.ledger)
            check(not self.eligible and self.balance == self.limit * len(self.prefixes) - spent,
                  "unbalanced second pass")


def chain_hits(folder, report, modes):
    """Map split targets to first-present partitions and collect their stopping prefixes.

    The separate absence audit verifies the prices of these prefixes. No
    mass is removed here until a child price is verified in best.tsv.
    """
    limit = report.get("absence_prefix")
    if limit is None or "split" not in modes.values():
        return {}
    check(type(limit) is int and 0 < limit <= 32 and not report["chart_split"] and
          set(modes.values()) == {"split"}, "invalid chain policy")
    hits = {}
    for i in modes:
        modes[i] = "chain"
    for row in records(folder / "absence.tsv", ABSENCE):
        i = number(row["box"])
        check(i in modes and i not in hits and row["rejected"] in ("0", "1"), "invalid chain record")
        if row["rejected"] == "1":
            hits[i] = row
    return hits


class Audit13(Audit):
    input_schema = V2

    def __init__(self, archive, prior, ancestor, folder, case):
        super().__init__(archive, prior, ancestor, folder, case)
        self.chains = chain_hits(folder, self.report, self.modes)

    @staticmethod
    def premise(folder):
        return live(folder, a13=True)

    def sweep(self, root, choices, mode, budget):
        if mode == "chain":
            return 0, 0, 0, 0, set()  # Prefix prices are not individual trial cells.
        return super().sweep(root, choices, mode, budget)

    def replacement(self, box, root, mode, choices, fresh):
        if mode != "chain":
            return super().replacement(box, root, mode, choices, fresh)
        if box not in self.chains:
            return None
        hit = self.chains[box]
        end = number(hit["prefix"])
        check(0 < end <= min(len(choices), self.report["absence_prefix"]), "bad chain length")
        ordered = [first[0] for first, _ in resumed.ordered(choices, "single", self.priority)]
        compare(hit, dict(questions=str(len(choices)), last_site=str(ordered[end-1].site),
                          last_states=str(ordered[end-1].states)), "chain stopping question")
        need, ban, parts = root.need, root.ban, []
        for q in ordered[:end]:
            yes = count(self.n, need | {q.mask}, ban)
            if yes:
                parts.append((need | {q.mask}, ban, yes))
            ban = ban | {q.mask}
        no = count(self.n, need, ban)
        if no:
            parts.append((need, ban, no))
        check(sum(m for _, _, m in parts) == root.mass, f"incomplete chain at box {box}")
        return parts


def audit(archive, prior, ancestor, current, case, output, a13=False):
    folder = current / ("target-d10" if case == "d10" else f"plan-{case}")
    runner = Audit13 if a13 else Audit
    replay = runner(archive, prior, source(ancestor, case, a13), folder, case)
    replay.verify()
    output.mkdir(parents=True, exist_ok=True)
    with (output / f"{case}-continued.tsv").open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=LEDGER, delimiter="\t", lineterminator="\n",
                                extrasaction="ignore")
        writer.writeheader()
        writer.writerows(replay.ledger)
    keys = ("roots", "boxes", "tests", "proofs", "open")
    print(case, "verified", *(f"{k}={replay.report[k]}" for k in keys),
          f"protected={sum(r['first'] for r in replay.ledger)}",
          f"closed={sum(r['closed'] for r in replay.ledger)}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("a7", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--a13", action="store_true", help="check A13 against pinned A12")
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.a7, args.prior, args.current, case, args.output, args.a13)


if __name__ == "__main__":
    main()
