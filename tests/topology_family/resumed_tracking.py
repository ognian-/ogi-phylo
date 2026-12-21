#!/usr/bin/env python3
"""Compare A11 d10 visits on the same A10 boxes and archived A4 searches.

python3 -B tests/topology_family/resumed_tracking.py A4_RUN A7_RUN A10_RUN A11_RUN OUT_DIR

Run once per A11 variant. Check the schedule and proof receipts separately.
Candidate counts are named binary refinements conditional on score 628.
The A4 trial labels use displayed clades, including those on polytomies.

In intersections.tsv, leaders.tsv and opportunities.tsv, seed is the A10
box ID and box is the A11 ID. visits.tsv links the two IDs to the A7 node.
Priority eligibility requires positive counts on both sides. The A10
direct closure question 525/2 is always included as a control, even with
no priority flag. Ranks are one-based. Trial ranks count the first test
involving the question, so they can differ from question ranks for pairs.
"""

import argparse
from collections import defaultdict
from pathlib import Path

from box_tracking import Box, Visit, control_overlap, leaders, mass
from boxes import BOXES, TRIALS, VISITS, Box as RankBox, ranked
from campaign import data, table
from followthrough import observations, tally
from independent import dataset
from lineage import Family, count
from optimal import check
from profiles import compare, masks
from projections import Panel, records
from propagate import CELLS
from questions import menu
from resumed import SCHEDULE, live, ordered, priorities, terminals
from tracking import holds


def family(panel, row):
    return Family(masks(row["required"], panel.n) | {panel.full}, masks(row["forbidden"], panel.n),
                  int(row["mass"]), bool(int(row["rejected"])))


def load(panel, prior, folder):
    retained = terminals(folder)
    groups, probes = defaultdict(list), defaultdict(list)
    for r in records(folder / "boxes.tsv", BOXES):
        i = int(r["seed"])
        groups[i].append(Box(int(r["id"]), i, int(r["parent"]), family(panel, r),
                             int(r["max_cells"]), int(r["proof"])))
    for r in records(folder / "trials.tsv", TRIALS):
        probes[int(r["parent"])].append(r)

    visits, timing, tests = {}, {}, {}
    streams = records(folder / "visits.tsv", VISITS), records(folder / "schedule.tsv", SCHEDULE)
    for i, row, schedule in zip(prior, *streams, strict=True):
        compare(schedule, dict(box=str(i), seed=prior[i]["seed"], mode=row["mode"]), "schedule origin")
        root, *children = groups.pop(i)
        check(row["seed"] == str(i) and not root.parent and all(b.parent == root.id for b in children),
              "unexpected box parent")
        old, new = family(panel, prior[i]), root.family
        check(not old.rejected and old.need == new.need and old.ban == new.ban and
              old.size == new.size == int(row["initial"]), "changed A10 premise")
        trials = probes.pop(root.id, [])
        work = sum(int(t["work"]) for t in trials)
        check(len(trials) == int(row["tests"]) and work == int(schedule["trials"]) == int(row["work"]),
              "wrong trial work")
        replaced = (row["mode"] == "split" and trials) or any(int(t["rejected"]) for t in trials)
        candidates = children if replaced or new.rejected else [root]
        final = [b for b in candidates if not b.family.rejected]
        check(all(b.id in retained for b in final) and len(final) == int(row["open"]) and
              mass(final) == int(row["residual"]), "terminal labels differ")
        visits[i] = Visit(row["mode"], int(row["questions"]), len(trials), work, int(row["stopped"]),
                          root, candidates, final)
        timing[i], tests[i] = schedule, trials
    check(not probes and not groups, "surplus boxes or trials")
    return visits, timing, tests


def labels(prior, visits, trials, output):
    origins, hits = defaultdict(list), defaultdict(list)
    for i, r in prior.items():
        origins[int(r["seed"])].append(i)
    rows = []
    for t in trials:
        head = [t[k] for k in ("case", "seed", "mode", "phase", "score", "control", "control_status",
                               "a7", "a7_status")]
        tail = [""] * 5
        if t["a7_status"] == "open":
            # Use the A10 masks before any new price on the inherited root.
            matches = []
            for i in origins[t["a7"]]:
                f = visits[i].initial.family
                if f.need <= t["present"] and f.ban.isdisjoint(t["present"]):
                    matches.append(i)
            check(len(matches) <= 1, "overlapping A10 labels")
            if matches:
                i, = matches
                v = visits[i]
                hits[v.initial.id].append(t)
                after = [b for b in v.final if holds(t, b.family)]
                check(len(after) <= 1, "overlapping A11 labels")
                if after and after[0].parent:
                    hits[after[0].id].append(t)
                tail = [i, v.initial.id, v.mode, after[0].id if after else "", int(bool(after))]
        rows.append([*head, *tail, t["sha256"]])
    table(output / "trials.tsv", "case seed mode phase score control_node control_status a7_node a7_status "
          "a10_box a11_root visit_mode a11_box a11_open sha256", rows)
    return hits


def closures(visits, timing, tests, report, output):
    """First complete local proof, including both one- and two-question tests."""
    rows, direct = [], {}
    for i, v in visits.items():
        prefix = 0
        for j, r in enumerate(tests[i], 1):
            prefix += int(r["work"])
            sizes = [int(r[k + "_mass"]) for k in CELLS]
            proofs = [int(r[k + "_proof"]) for k in CELLS]
            check(sum(sizes) == v.initial.family.size and
                  all(bool(x) == bool(p) for x, p in zip(sizes, proofs, strict=True)), "incomplete trial")
            if sum(1 << k for k, x in enumerate(sizes) if x) != int(r["rejected"]):
                continue
            check(not v.final and (not report["early_stop"] or j == v.tests), "unresolved direct exclusion")
            direct[i] = j
            rows.append([timing[i]["seed"], i, v.initial.id, v.mode, j, r["first_site"], r["first_states"],
                         r["second_site"], r["second_states"], *proofs, v.tests, prefix, v.work,
                         v.tests - j, v.work - prefix])
            break
        check(timing[i]["closed"] == str(int(i in direct)), "wrong closure flag")
    table(output / "closures.tsv", "a7_node a10_box a11_root mode test first_site first_states second_site "
          "second_states yy_proof yn_proof ny_proof nn_proof tests prefix_work trial_work suffix_tests suffix_work",
          rows)
    print("Direct closures", direct, "later trial work", sum(r[-1] for r in rows))
    return direct


def summaries(visits, timing, hits, inside, output):
    def metrics(current):
        total = mass(current)
        common = sum(inside[b.id] for b in current)
        return [len(current), total, common, total - common, max((b.cells for b in current), default=0),
                *tally([t for b in current for t in hits[b.id]])]

    columns = "boxes mass control_open control_rejected max_cells starts outcomes at629"
    stages = []
    for label, group in (("a10", lambda v: [v.initial]), ("repriced", lambda v: v.baseline()),
                         ("a11", lambda v: v.final)):
        values = metrics([b for v in visits.values() for b in group(v)])
        stages.append([label, *values])
        print(label, "fraction of A10", values[1] / stages[0][2], "outside control",
              values[3] / values[1] if values[1] else "-", "starts/outcomes/629", values[-3:])
    table(output / "stages.tsv", "stage " + columns, stages)
    rows = []
    for i, v in visits.items():
        s = timing[i]
        rows.append([s["seed"], i, v.initial.id, v.mode, v.initial.family.size, v.tests, v.stopped,
                     s["spent"], s["closed"], ",".join(str(b.id) for b in v.final) or "-", *metrics(v.final)])
    table(output / "visits.tsv", "a7_node a10_box a11_root mode initial tests stopped spent closed "
          "a11_boxes " + columns, rows)


def test_keys(row):
    return {(int(row[k + "_site"]), int(row[k + "_states"])) for k in ("first", "second")
            if int(row[k + "_site"])}


def first_tests(choices, mode, priority):
    result = {}
    for j, pair in enumerate(ordered(choices, mode, priority), 1):
        for entry in pair:
            if entry:
                q = entry[0]
                result.setdefault((q.site, q.states), j)
    return result


def support(n, f, q):
    if q.mask in f.need:
        return f.size
    if q.mask in f.ban:
        return 0
    return count(n, f.need | {q.mask}, f.ban)


def eligibility(panel, source, report, visits, timing, tests, direct, output):
    """Use the same control and A10 IDs for every run, even unprioritized runs."""
    priority = priorities(report["priority"], len(panel.columns))
    questions = menu(source, panel)
    by_key = {(q.site, q.states): q for q in questions}
    tracked = sorted(priority.keys() | {(525, 2)})
    rows = []
    for i, v in visits.items():
        f = v.initial.family
        answers = {k: support(panel.n, f, by_key[k]) for k in tracked if k in by_key}
        eligible = {k for k, yes in answers.items() if 0 < yes < f.size}
        ranks, balanced, scheduled = {}, {}, {}
        if eligible and v.mode != "carry" and not f.rejected:
            choices = ranked(panel.n, questions, RankBox(i, f.need - {panel.full}, f.ban,
                                                        f.size, v.initial.cells, False))
            ranks = {(q.site, q.states): j for j, (q, _) in enumerate(choices, 1)}
            check(len(choices) == v.question_count and eligible <= ranks.keys(), "wrong conditional menu")
            balanced = first_tests(choices, v.mode, {})
            scheduled = first_tests(choices, v.mode, priority)
        for k in tracked:
            seen = [j for j, r in enumerate(tests[i], 1) if k in test_keys(r)]
            first = scheduled.get(k)
            check((seen[0] if seen else None) == (first if first and first <= v.tests else None),
                  "wrong priority trial")
            if k in answers:
                yes = answers[k]
                status = "eligible" if k in eligible else "required" if yes else "forbidden"
                kept = sum(support(panel.n, b.family, by_key[k]) for b in v.final)
                check(kept <= yes and mass(v.final) - kept <= f.size - yes, "support increased")
                counts = [yes, f.size - yes, kept, mass(v.final) - kept]
            else:
                status, counts = "unavailable", ["-"] * 4
            rows.append([timing[i]["seed"], i, v.mode, *k, priority[k] + 1 if k in priority else "",
                         status, ranks.get(k, ""), balanced.get(k, ""), first or "", seen[0] if seen else "",
                         len(seen), int(direct.get(i) in seen), *counts])
    table(output / "priority.tsv", "a7_node a10_box mode site states priority status balance_rank "
          "balanced_first scheduled_first observed_first tested closes initial_yes initial_no final_yes final_no",
          rows)
    for key in tracked:
        active = [r for r in rows if tuple(r[3:5]) == key and r[6] == "eligible"]
        print("Priority", key, "eligible boxes", len(active), "tested boxes", [r[1] for r in active if r[11]],
              "closes", [r[1] for r in active if r[12]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("run", "a7", "a10", "a11", "output"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    source, ancestor, folder = (p / "target-d10" for p in (args.a7, args.a10, args.a11))
    digest, prior = live(ancestor)
    report = data(folder / "disjoint.json")
    compare(report, dict(schema="larch3.continuation.v1", source_sha256=data(source / "RESULT.json")["source_sha256"],
                         conditional=True, ceiling=628, premise_sha256=digest, roots=len(prior)), "d10 continuation")
    _, columns, _, _, _ = dataset(args.run / "search/warm/original/search/source.pb", source)
    panel = Panel(columns)
    visits, timing, tests = load(panel, prior, folder)
    control, _, trials = observations(args.run, args.a7, panel)
    args.output.mkdir()
    hits = labels(prior, visits, trials, args.output)
    direct = closures(visits, timing, tests, report, args.output)
    inside = control_overlap(panel.n, {i: family(panel, row) for i, row in prior.items()},
                             control, visits, args.output)
    summaries(visits, timing, hits, inside, args.output)
    eligibility(panel, source, report, visits, timing, tests, direct, args.output)
    leaders(panel, source, folder, visits, hits, inside, args.output)


if __name__ == "__main__":
    main()
