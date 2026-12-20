#!/usr/bin/env python3
"""Follow the 82 archived d10 trials through the A8 clade questions.

python3 -B tests/topology_family/followthrough.py A4_RUN A7_RUN A8_RUN OUT_DIR

Check the price receipts separately. The reported counts cover candidate
binary refinements at target 628. Trial labels test displayed clades on the
literal trees (including polytomies) and imply no score bound on those trees.

The chart and priced columns compare the two selected questions per focus
after repricing the A7 roots. The joint column hypothetically intersects all
tested exclusions at each root. It does not sum overlapping excluded counts.
The A7 control is applied separately, using exact common topology counts.
Each observed answer pattern answers yes to the listed site/state-bit pairs
and no to every other clade question for that seed. Site numbers start at 1.
For multistate sites these answers say nothing about perfection by themselves.
In trials.tsv, seed denotes the archived optimizer seed. In other tables
seed denotes the corresponding A7 node. Alternative counts are conditional
on entering that node. Each has already passed the A7 control in full.
"""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from campaign import data, table
from independent import dataset
from lineage import Family, adaptive, count, load, overlaps, terminal
from optimal import check
from pairs import residual
from profiles import compare, masks
from projections import Panel, records
from questions import FAMILIES, QUESTIONS, choose, menu
from signals import audit
from target import number


FOCUS = (36, 289)
STAGES = ("a7", "repriced", "chart", "priced", "joint")


def observations(run, prior, panel):
    """Rescore each distinct literal once and locate it in both A7 runs."""
    memo = {}
    stages, hits = [], []
    for case in ("control-d10", "target-d10"):
        folder = prior / case
        stages.append(adaptive(folder, panel.n, panel.columns, load(folder, panel.n)))
        hits.append(audit(run, None, folder, memo=memo))
    clades = {pin: tree[2] for (_, pin), tree in memo.items()}
    keys = ("case", "seed", "mode", "phase", "score", "sha256")
    trials = []
    for c, t in zip(*hits, strict=True):
        check(all(c[k] == t[k] for k in keys), "different A4 trials")
        present = clades[t["sha256"]]
        t["control"], t["control_status"] = terminal(stages[0], present, c)
        t["a7"], t["a7_status"] = terminal(stages[1], present, t)
        t["present"] = present
        trials.append(t)
    roots = {i: f for i, f in stages[1][0].items() if not f.rejected}
    return stages[0][0], roots, trials


def questions(folder, prior, panel, roots):
    """Recover every distinct support from the named observations."""
    rows = {seed: [] for seed in FOCUS}
    for r in records(folder / "questions.tsv", QUESTIONS):
        seed = int(r["seed"])
        check(seed in rows and all(r[k] in ("0", "1") for k in
              ("chart", "priced", "yes_rejected", "no_rejected")), "wrong focus or flag")
        rows[seed].append(r)
    choices = menu(prior / "target-d10", panel)
    for seed, lines in rows.items():
        f = roots[seed]
        # No known optimum is assumed at the conditional d10 ceiling.
        source = iter(lines)
        _, chart, priced = choose(panel, choices, f.need, f.ban, f.size, seed, source, number,
                                  lambda *_: 0)
        check(next(source, None) is None and chart and priced, f"unexpected questions at seed {seed}")
        print("A7 node", seed, "questions", len(lines), "binary", sum(int(r["binary"]) for r in lines),
              "yes/no exclusions", [sum(int(r[k + "_rejected"]) for r in lines) for k in ("yes", "no")])
    return rows


def families(folder, panel, roots, choices):
    """Trace the selected branches and verify the terminal coverage."""
    groups = defaultdict(dict)
    for i, row in enumerate(records(folder / "families.tsv", FAMILIES), 1):
        seed, branch = int(row["seed"]), row["branch"]
        check(int(row["node"]) == i and seed in roots and branch not in groups[seed]
              and row["rejected"] in ("0", "1"), "wrong A8 family")
        groups[seed][branch] = row
    check(groups.keys() == roots.keys(), "missing A7 roots")
    for seed, group in groups.items():
        f = roots[seed]
        root = group["root"]
        split = seed in choices and root["rejected"] == "0"
        check(set(group) == ({"root", "yes", "no"} if split else {"root"}), "wrong A8 successors")
        for branch, row in group.items():
            need, ban, mass = f.need, f.ban, f.size
            if branch == "root":
                check(row["parent"] == "0", "wrong root parent")
            else:
                q, = [r for r in choices[seed] if r["priced"] == "1"]
                mask = int(q["mask"], 16)
                if branch == "yes":
                    need = need | {mask}
                else:
                    ban = ban | {mask}
                mass = int(q[branch + "_mass"])
                check(row["parent"] == root["node"] and row["rejected"] == q[branch + "_rejected"]
                      and row["proof"] == q[branch + "_proof"], "wrong chosen branch")
            status = "rejected" if int(row["rejected"]) else "split" if branch == "root" and split else "open"
            check(row["status"] == status and int(row["mass"]) == mass and
                  masks(row["required"], panel.n) | {panel.full} == need and
                  masks(row["forbidden"], panel.n) == ban, "wrong family assignment")
    return groups


def side(trial, question):
    return "yes" if int(question["mask"], 16) in trial["present"] else "no"


def rejected(trial, question):
    return int(question[side(trial, question) + "_rejected"])


def tally(rows):
    return [sum(t["phase"] == "before" for t in rows),
            sum(t["phase"] == "after" for t in rows),
            sum(t["phase"] == "after" and t["score"] == 629 for t in rows)]


def patterns(n, choices, roots, visits, output):
    """Count complete answer combinations observed in at least one A4 tree."""
    data = []
    for seed, lines in choices.items():
        profiles = defaultdict(list)
        for t in visits[seed]:
            yes = tuple(i for i, q in enumerate(lines) if side(t, q) == "yes")
            profiles[yes].append(t)
        f = roots[seed]
        seen = best = 0
        masks = {int(r["mask"], 16) for r in lines}
        for i, (indices, rows) in enumerate(sorted(profiles.items()), 1):
            for t in rows:
                t["pattern"] = i
            yes = {int(lines[j]["mask"], 16) for j in indices}
            signature = ",".join(lines[j]["site"] + "/" + lines[j]["states"] for j in indices)
            mass = count(n, f.need | yes, f.ban | (masks - yes))
            seen += mass
            starts, outcomes, winners = tally(rows)
            if winners:
                best += mass
            data.append([seed, i, signature or "-", mass, starts, outcomes, winners,
                         sum(rejected(rows[0], q) for q in lines)])
        check(seen <= f.size, "observed patterns exceed their A7 family")
        print("A7 node", seed, "observed patterns", len(profiles), "mass share", seen / f.size,
              "share in patterns with a 629 outcome", best / f.size)
    table(output / "patterns.tsv", "seed pattern yes mass starts outcomes at629 rejecting_questions", data)


def alternatives(choices, visits, output):
    results = []
    fields = "seed site states binary mask chart priced yes_rejected no_rejected yes_mass no_mass"
    for seed, lines in choices.items():
        for r in lines:
            kept = sum(int(r[k + "_mass"]) for k in ("yes", "no") if not int(r[k + "_rejected"]))
            row = [r[k] for k in fields.split()] + [kept]
            for k in ("yes", "no"):
                row.extend(tally([t for t in visits[seed] if side(t, r) == k]))
            row.extend(tally([t for t in visits[seed] if not rejected(t, r)]))
            results.append(row)
            if int(r["chart"]) or int(r["priced"]):
                print("A7 node", seed, "site", r["site"], "states", r["states"],
                      "chart/priced", r["chart"], r["priced"], "yes/no/kept trial tallies", row[-9:])
    # These are conditional on entering the root, before any A8 root exclusion.
    table(output / "alternatives.tsv", fields + " retained" +
          "".join(f" {k}_{v}" for k in ("yes", "no", "retained") for v in ("starts", "outcomes", "at629")),
          results)


def admitted(n, root, excluded, tests):
    """Intersect the necessary answers, accounting for overlapping rejections."""
    if excluded:
        return Family(root.need, root.ban, 0, True)
    need = root.need | {int(q["mask"], 16) for q in tests if int(q["no_rejected"])}
    ban = root.ban | {int(q["mask"], 16) for q in tests if int(q["yes_rejected"])}
    size = root.size if need == root.need and ban == root.ban else count(n, need, ban)
    return Family(need, ban, size, size == 0)


def coverage(n, control, roots, choices, groups, visits, output, report):
    """Intersect each retained A7 subfamily with the adaptive control terminals."""
    matrix = overlaps(n, roots, control)
    totals, results, common = defaultdict(Counter), [], []
    for seed, f in roots.items():
        initial = {j: matrix[seed, j] for j in control if (seed, j) in matrix}
        check(sum(initial.values()) == f.size, "A7 root outside control before adaptive exclusions")
        if seed in FOCUS:
            check(all(not control[j].rejected for j in initial), "focus outside A7 control open cells")
        lines = choices.get(seed, [])
        stages = {"a7": [], "repriced": [], "chart": [q for q in lines if int(q["chart"])],
                  "priced": [q for q in lines if int(q["priced"])], "joint": lines}
        for stage, tests in stages.items():
            excluded = stage != "a7" and int(groups[seed]["root"]["rejected"])
            part = admitted(n, f, excluded, tests)
            if stage == "joint" and lines and part.size:
                # Check both large conjunctions with the earlier recursive
                # inclusion-exclusion algorithm as well as intersections.py.
                check(residual(n, part.need, part.ban) == part.size, "joint count mismatch")
            matches = [t for t in visits[seed] if not excluded and not any(rejected(t, q) for q in tests)]
            pieces = initial if part.size == f.size else {}
            if 0 < part.size < f.size:
                for j in initial:
                    g = control[j]
                    pieces[j] = count(n, part.need | g.need, part.ban | g.ban)
            check(sum(pieces.values()) == part.size, "control intersection mismatch")
            for j, mass in pieces.items():
                if mass:
                    common.append([seed, stage, j, int(control[j].rejected), mass])
            shared = sum(size for j, size in pieces.items() if not control[j].rejected)
            values = [part.size, shared, part.size - shared, *tally(matches)]
            totals[stage].update(dict(enumerate(values)))
            results.append([seed, stage, *values])
            if seed in FOCUS:
                print("A7 node", seed, stage, "share retained", part.size / f.size,
                      "share removed", (f.size - part.size) / f.size,
                      "starts/outcomes/629", values[-3:])
            if stage == "priced":
                check(part.size == sum(int(r["mass"]) for r in groups[seed].values()
                                      if r["status"] == "open"), "wrong A8 open mass")
    check(str(totals["priced"][0]) == report["residual"], "wrong reported residual")
    for stage in STAGES:
        values = [totals[stage][i] for i in range(6)]
        results.append(["all", stage, *values])
        print(stage, "share retained", values[0] / totals["a7"][0],
              "share outside control", values[2] / values[0] if values[0] else "-",
              "starts/outcomes/629", values[-3:])
    table(output / "coverage.tsv", "seed stage mass control_open control_rejected starts outcomes at629", results)
    table(output / "intersections.tsv", "seed stage control_node control_rejected intersection", common)


def labels(trials, choices, groups, output):
    rows = []
    for t in trials:
        head = [t[k] for k in ("case", "seed", "mode", "phase", "score", "control", "control_status",
                               "a7", "a7_status")]
        tail = [""] * 6
        if t["a7_status"] == "open":
            seed = t["a7"]
            lines = choices.get(seed, [])
            root = groups[seed]["root"]
            chart = next((q for q in lines if int(q["chart"])), None)
            priced = next((q for q in lines if int(q["priced"])), None)
            branch = side(t, priced) if root["status"] == "split" else "root"
            row = groups[seed][branch]
            lost = [q for q in lines if rejected(t, q)]
            tail = [row["node"], branch, row["status"], side(t, chart) if chart else "",
                    len(lost), int(row["status"] == "open" and not lost)]
        rows.append([*head, t.get("pattern", ""), *tail, t["sha256"]])
    table(output / "trials.tsv", "case seed mode phase score control_node control_status a7_node a7_status "
          "pattern a8_node a8_branch a8_status chart_branch rejecting_questions joint_open sha256", rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("run", "prior", "current", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    folder = args.current / "target-d10"
    source = args.prior / "target-d10"
    report = data(folder / "extension.json")
    digest = sha256((source / "RESULT.json").read_bytes() + (source / "adaptive.tsv").read_bytes())
    compare(report, dict(premise_sha256=digest.hexdigest(), ceiling=628, conditional=True,
                         focus=",".join(map(str, FOCUS))), "A8 premise")
    _, columns, _, _, _ = dataset(args.run / "search/warm/original/search/source.pb", source)
    panel = Panel(columns)
    control, roots, trials = observations(args.run, args.prior, panel)
    visits = defaultdict(list)
    for t in trials:
        if t["a7_status"] == "open":
            visits[t["a7"]].append(t)
    choices = questions(folder, args.prior, panel, roots)
    groups = families(folder, panel, roots, choices)
    args.output.mkdir()
    alternatives(choices, visits, args.output)
    patterns(panel.n, choices, roots, visits, args.output)
    coverage(panel.n, control, roots, choices, groups, visits, args.output, report)
    labels(trials, choices, groups, args.output)


if __name__ == "__main__":
    main()
