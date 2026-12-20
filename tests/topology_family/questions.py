#!/usr/bin/env python3
"""Replay A8 clade questions, split selection and family coverage.

Run python3 -B tests/topology_family/questions.py R21_ARCHIVE A7_RUN A8_RUN [--case d6].
Use --output DIR to record one <case>-questions.tsv comparison per case.
For each ranking, max_cells and mass summarize the surviving branches of
its selected question after branch pricing, irrespective of the root price.
The prior adaptive families and separately checked pricing decisions are
premises. Recompute the available questions from the literal observations.
"""

import argparse
import csv
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from grammar import PUBLICATION
from intersections import residual
from joint import read
from lookahead import candidates
from optimal import check
from pairs import crosses
from profiles import CASES, compare, masks, prior_family, winner_count
from projections import ADAPTIVE, load, records
from signals import measurements
from target import number


FAMILIES = ("node seed parent branch required forbidden mass arity types max_cells active constant "
            "proof rejected status score trees").split()
QUESTIONS = ("seed site states binary mask yes_mass no_mass yes_cells no_cells yes_proof no_proof "
             "yes_rejected no_rejected chart priced").split()
WINNER = "site states tips yes_rejected no_rejected max_cells mass".split()
SUMMARY = ("seed prior status mass max_cells binary multistate yes_rejected no_rejected".split()
           + [f"{rule}_{key}" for rule in ("chart", "priced") for key in WINNER])


@dataclass(frozen=True)
class Question:
    site: int
    states: int
    mask: int
    binary: bool


def menu(folder, panel):
    """Deduplicate by tip mask, preferring binary representatives.

    Each union of non-reference states of an informative multistate
    column is only a question about a clade. Neither answer establishes
    that the whole column is perfect.
    """
    distinct = {}
    for site, mask in candidates(folder, panel).items():
        col = panel.columns[site - 1]
        state, = set(col) - {col[0]}
        distinct[mask] = Question(site, state, mask, True)
    for site in panel.sites:
        col = panel.columns[site - 1]
        derived = sorted(set(col) - {col[0]})
        if len(derived) < 2:
            continue
        carriers = {a: sum(1 << i for i, b in enumerate(col[1:]) if b == a) for a in derived}
        for size in range(1, len(derived) + 1):
            for subset in combinations(derived, size):
                mask = sum(carriers[a] for a in subset)
                if 1 < mask.bit_count() < panel.n:
                    distinct.setdefault(mask, Question(site, sum(subset), mask, False))
    return sorted(distinct.values(), key=lambda q: (q.site, q.states))


def families(archive, prior, case, partitioned):
    folder = prior / ("target-d10" if case == "d10" else f"plan-{case}")
    pins = {}
    for line in (PUBLICATION / "benchmark-a7-b7.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    for name in ("adaptive.tsv", "adaptive.json"):
        digest = sha256((folder / name).read_bytes()).hexdigest()
        check(digest == pins[f"{folder.name}/{name}"], f"foreign A7 {name}")
    plan, panel = load(archive, folder, folder, case)
    prior_report = read(folder / "adaptive.json")
    roots = {number(row["node"]): row for row in records(folder / "adaptive.tsv", ADAPTIVE)
             if row["status"] == "open" or (partitioned and row["status"] == "rejected")}
    live = [r for r in roots.values() if r["status"] == "open"]
    compare(prior_report, dict(open=len(live), source_sha256=plan["source_sha256"],
                               residual=str(sum(int(r["mass"]) for r in live))), "A7")
    digest = sha256((folder / "RESULT.json").read_bytes() + (folder / "adaptive.tsv").read_bytes())
    return plan, panel, roots, menu(folder, panel), digest.hexdigest()


def options(panel, questions, need, ban, mass):
    """A clade is eligible only when both constrained families are nonempty."""
    need = need | {panel.full}
    for q in questions:
        if q.mask in need or q.mask in ban or any(crosses(q.mask, x) for x in need):
            continue
        yes = need | {q.mask}
        present = residual(panel.n, yes, ban)
        check(0 <= present <= mass, f"invalid marginal at site {q.site}")
        if 0 < present < mass:
            a = panel.profile(yes, ban)
            b = panel.profile(need, ban | {q.mask})
            yield q, present, a, b


@dataclass
class Proposal:
    question: Question
    cells: tuple
    masses: tuple
    proofs: tuple
    rejected: tuple
    flags: tuple

    def rank(self, priced):
        def pair(values):
            retained = tuple(0 if priced and self.rejected[i] else v for i, v in enumerate(values))
            return max(retained), min(retained)

        return (*pair(self.cells), *pair(self.masses), self.question.site, self.question.states)


def choose(panel, questions, need, ban, mass, seed, rows, proof, counts):
    """Check all eligible questions, including the ones that lost both rankings."""
    choices = []
    for q, yes, a, b in options(panel, questions, need, ban, mass):
        label = f"seed {seed} question {q.site}/{q.states}"
        no = residual(panel.n, need | {panel.full}, ban | {q.mask})
        check(no and yes + no == mass, f"{label} lost refinements")
        entry = next(rows, None)
        check(entry is not None, f"missing {label}")
        compare(entry, dict(seed=str(seed), site=str(q.site), states=str(q.states),
                            binary=str(int(q.binary)), mask=f"{q.mask:x}", yes_mass=str(yes),
                            no_mass=str(no), yes_cells=str(a.max_cells), no_cells=str(b.max_cells)), label)
        proofs = tuple(proof(entry[f"{side}_proof"]) for side in ("yes", "no"))
        rejected = tuple(number(entry[f"{side}_rejected"]) for side in ("yes", "no"))
        check(max(rejected) <= 1, f"invalid rejection at {label}")
        if rejected[0]:
            check(not counts(need | {q.mask}, ban), f"{label} excludes a known optimum on yes")
        if rejected[1]:
            check(not counts(need, ban | {q.mask}), f"{label} excludes a known optimum on no")
        choices.append(Proposal(q, (a.max_cells, b.max_cells), (yes, no), proofs, rejected,
                                (entry["chart"], entry["priced"])))

    if not choices:
        return [], None, None
    chart = min(choices, key=lambda x: x.rank(False))
    priced = min(choices, key=lambda x: x.rank(True))
    for p in choices:
        check(p.flags == (str(int(p is chart)), str(int(p is priced))),
              f"wrong winning flags at seed {seed} site {p.question.site}/{p.question.states}")
    return choices, chart, priced


def controls(archive, case, plan, panel):
    """Check the full known optimal families, or the R21 witness on d2 and d6."""
    family = prior_family(case, plan)
    if family is not None:
        check(family.score == plan["upper"], "wrong prior optimum")
        return family.total, lambda need, ban: winner_count(family, need, ban)
    if "conditional_upper" in plan:
        return 0, lambda need, ban: 0

    path = archive / "candidate/panels/validation/cold" / case / "solution/witness.pb"
    ranks = {k.encode(): i for i, k in enumerate(plan["mask_order"])}
    pins = (plan["reference_sha256"], plan["observations_sha256"])
    score, _, present, _ = measurements(path, ranks, pins, panel.columns)
    check(score == plan["upper"], "unexpected R21 witness score")
    return 1, lambda need, ban: int(need <= present and not ban & present)


def comparison(seed, source, root, choices, chart, priced):
    out = dict(seed=seed, prior=source["status"], status=root["status"], mass=source["mass"],
               max_cells=source["max_cells"], binary=sum(p.question.binary for p in choices),
               multistate=sum(not p.question.binary for p in choices),
               yes_rejected=sum(p.rejected[0] for p in choices),
               no_rejected=sum(p.rejected[1] for p in choices))
    for name, p in (("chart", chart), ("priced", priced)):
        values = ((p.question.site, p.question.states, p.question.mask.bit_count(), *p.rejected,
                   p.rank(True)[0], sum(p.rank(True)[2:4])) if p else ("-",) * len(WINNER))
        for key, value in zip(WINNER, values, strict=True):
            out[f"{name}_{key}"] = value
    return out


def audit(archive, prior, current, case, output):
    folder = current / ("target-d10" if case == "d10" else f"plan-{case}")
    report = read(folder / "extension.json")
    partitioned = report["partitioned"]
    check(type(partitioned) is bool, "invalid partitioned flag")
    check(not partitioned or case in ("d5", "d7", "d8"), "no prior optimum count for this control")
    plan, panel, roots, questions, digest = families(archive, prior, case, partitioned)
    ceiling = plan.get("conditional_upper", plan["upper"])
    compare(report, dict(schema="larch3.extension.v1", source_sha256=plan["source_sha256"],
                         ceiling=ceiling, conditional="conditional_upper" in plan, premise_sha256=digest),
            "extension identity")
    text = report["focus"]
    check(type(text) is str, "invalid focus")
    focus = [number(token) for token in text.split(",")] if text else []
    check(focus == sorted(set(focus)) and set(focus) <= roots.keys(), "invalid focus list")
    expected, counts = controls(archive, case, plan, panel)
    entries = records(folder / "families.tsv", FAMILIES)
    trials = records(folder / "questions.tsv", QUESTIONS)
    statuses = Counter()
    summaries = []
    proofs = nodes = total = left = excluded = largest = winners = tested = 0

    def proof(token):
        nonlocal proofs
        proofs += 1
        check(token == str(proofs), f"out-of-order proof {proofs}")
        return proofs

    def enter(seed, parent, branch, need, ban, mass, trial=None):
        nonlocal nodes
        nodes += 1
        row = next(entries, None)
        label = f"node {nodes} seed {seed} {branch}"
        check(row is not None, f"missing {label}")
        check(masks(row["required"], panel.n) == need and masks(row["forbidden"], panel.n) == ban,
              f"{label} did not inherit the specified clades")
        profile = panel.profile(need, ban)
        compare(row, dict(node=str(nodes), seed=str(seed), parent=str(parent), branch=branch,
                          mass=str(mass), arity=str(profile.arity), types=str(profile.types),
                          max_cells=str(profile.max_cells), active=str(len(profile.active)),
                          constant=str(profile.constant)), label)
        if trial is None:
            proof(row["proof"])
        else:
            i = int(branch == "no")
            compare(row, dict(proof=str(trial.proofs[i]), rejected=str(trial.rejected[i])), label)
        check(row["rejected"] in ("0", "1"), f"invalid rejection at {label}")
        return row

    def finish(row, need, ban, split=False):
        nonlocal largest, left, excluded, winners
        rejected = row["rejected"] == "1"
        status = "rejected" if rejected else "split" if split else "open"
        check(row["status"] == status, f"wrong status on node {row['node']}")
        statuses[status] += 1
        if status != "split":
            count = counts(need, ban)
            check(not rejected or not count, f"rejected a known optimum at node {row['node']}")
            winners += count
            if rejected:
                excluded += int(row["mass"])
            else:
                left += int(row["mass"])
                largest = max(largest, int(row["max_cells"]))
            if partitioned:
                compare(row, dict(score=str(ceiling) if count else "-", trees=str(count)), "terminal")
                return
        check(row["score"] == row["trees"] == "-", "unexpected score or count")

    for seed, source in roots.items():
        need, ban = (masks(source[k], panel.n) for k in ("required", "forbidden"))
        mass = residual(panel.n, need | {panel.full}, ban)
        check(mass > 0 and source["mass"] == str(mass), f"inconsistent A7 mass at seed {seed}")
        total += mass
        row = enter(seed, 0, "root", need, ban, mass)
        parent = nodes
        selected = None
        if seed in focus:
            choices, chart, selected = choose(panel, questions, need, ban, mass, seed, trials, proof, counts)
            tested += len(choices)
            summaries.append(comparison(seed, source, row, choices, chart, selected))
        finish(row, need, ban, split=selected is not None)
        if row["status"] == "split":
            mask = selected.question.mask
            for i, (branch, a, b) in enumerate((("yes", need | {mask}, ban), ("no", need, ban | {mask}))):
                child = enter(seed, parent, branch, a, b, selected.masses[i], selected)
                finish(child, a, b)

    check(next(entries, None) is None and next(trials, None) is None, "surplus family or question")
    check(left + excluded == total and winners == expected, "incomplete terminal coverage")
    compare(report, dict(roots=len(roots), nodes=nodes, open=statuses["open"],
                         rejected=statuses["rejected"], splits=statuses["split"], candidates=tested,
                         proofs=proofs, max_cells=str(largest), residual=str(left)), "extension summary")
    if partitioned:
        compare(report, dict(score=ceiling, trees=str(winners)), "aggregate optimum")
    else:
        check("score" not in report and "trees" not in report, "unexpected aggregate")
    if output:
        output.mkdir(parents=True, exist_ok=True)
        with (output / f"{case}-questions.tsv").open("w") as stream:
            writer = csv.DictWriter(stream, fieldnames=SUMMARY, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(summaries)
    print(f"{case} verified roots={len(roots)} questions={tested} splits={statuses['split']} "
          f"open={statuses['open']} rejected={statuses['rejected']}", flush=True)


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
