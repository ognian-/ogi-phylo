#!/usr/bin/env python3
"""Track the d10 candidate families and archived search trials through A9.

python3 -B tests/topology_family/tracking.py A4_RUN A7_RUN A8_RUN A9_RUN OUT_DIR

Run propagate.py and best.py separately for the proof checks. Each A9 step
summarizes the deductions at that depth within every A7 seed, carrying
already finished seeds forward. Counts are exact at the conditional target
628 and do not establish feasibility. The 82 starts and 82 results are
classified by displayed clades, including on unresolved trees.

A8 priced takes the winning question at each surviving focus. A8 joint
intersects every A8 deduction there. The A7 control supplies a second,
independent set of open terminals on the same named leaves.

opportunities.tsv shows the three largest remaining seeds by mass and
the three widest by chart size, counting ties in seed order. For each,
the chosen question maximizes the smaller of the two named tree counts.
Ties use the first site and state bits. No bound credit is assumed.
"""

import argparse
from collections import defaultdict
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path

from campaign import data, table
from followthrough import admitted, families, observations, questions, tally
from independent import dataset
from lineage import Family, count, overlaps
from optimal import check
from profiles import compare, masks
from projections import Panel
from propagate import DEDUCTIONS, ROUNDS, records
from questions import menu, options


FOCUS = (36, 84, 160, 176, 289)


@dataclass
class Step:
    row: dict
    kept: Family
    tested: int
    added: set
    banned: set


def baseline(panel, prior, folder, roots):
    choices = questions(folder, prior, panel, roots)
    groups = families(folder, panel, roots, choices)
    priced, joint = {}, {}
    for i, f in roots.items():
        cuts = choices.get(i, [])
        excluded = int(groups[i]["root"]["rejected"])
        priced[i] = admitted(panel.n, f, excluded, [q for q in cuts if int(q["priced"])])
        joint[i] = admitted(panel.n, f, excluded, cuts)
    check(sum(f.size for f in priced.values()) == int(data(folder / "extension.json")["residual"]),
          "A8 residual differs")
    return priced, joint


def history(panel, folder, roots, report):
    """Check all post-deduction counts, including the final round of each seed."""
    choices = defaultdict(list)
    for row in records(folder / "deductions.tsv", DEDUCTIONS):
        choices[row["round"]].append(row)
    trace = defaultdict(list)
    for j, r in enumerate(records(folder / "rounds.tsv", ROUNDS), 1):
        i, status = int(r["seed"]), r["status"]
        check(i in roots and r["round"] == str(j) and int(r["step"]) == len(trace[i]) + 1,
              f"foreign or unordered round {j}")
        previous = trace[i][-1] if trace[i] else None
        check(not previous or previous.row["status"] == "reduce", "continuation after terminal")
        f = previous.kept if previous else roots[i]
        check(masks(r["required"], panel.n) | {panel.full} == f.need
              and masks(r["forbidden"], panel.n) == f.ban and int(r["mass"]) == f.size, "changed hierarchy")
        tests = choices.pop(r["round"], [])
        add = {int(q["mask"], 16) for q in tests if int(q["cut_no"])}
        ban = {int(q["mask"], 16) for q in tests if int(q["cut_yes"])}
        check((not tests or i in FOCUS) and status in ("fixed", "rejected", "reduce", "closed", "carried")
              and (status != "carried" or i not in FOCUS) and (status != "fixed" or i in FOCUS),
              f"wrong status or focus at round {j}")
        need, avoid = f.need | add, f.ban | ban
        check(r["rejected"] == str(int(status == "rejected")), "wrong round exclusion")
        size = 0 if status == "rejected" else f.size
        if add or ban:
            check(status in ("reduce", "closed"), "unexpected deductions")
            size = count(panel.n, need, avoid)
        check(size == int(r["kept"]) and size + int(r["removed"]) == f.size and
              (size == 0) == (status in ("closed", "rejected")) and
              (0 < size < f.size) == (status == "reduce"), f"wrong retained count at round {j}")
        trace[i].append(Step(r, Family(need, avoid, size, size == 0), len(tests), add, ban))
    check(not choices and trace.keys() == roots.keys() and
          all(t[-1].row["status"] != "reduce" for t in trace.values()), "incomplete propagation")
    final = [t[-1].kept for t in trace.values()]
    compare(report, dict(roots=len(roots), open=sum(bool(f.size) for f in final),
                         residual=str(sum(f.size for f in final))), "A9 final counts")
    return trace


def holds(trial, f):
    return not f.rejected and f.need <= trial["present"] and f.ban.isdisjoint(trial["present"])


def labels(trials, priced, joint, trace, output):
    rows = []
    for t in trials:
        head = [t[k] for k in ("case", "seed", "mode", "phase", "score", "control", "control_status",
                               "a7", "a7_status")]
        tail = [""] * 6
        if t["a7_status"] == "open":
            i = t["a7"]
            lost = next((s for s in trace[i] if not holds(t, s.kept)), None)
            last = trace[i][-1]
            tail = [int(holds(t, priced[i])), int(holds(t, joint[i])), last.row["round"],
                    last.row["status"], lost.row["step"] if lost else "", int(holds(t, last.kept))]
        rows.append([*head, *tail, t["sha256"]])
    table(output / "trials.tsv", "case seed mode phase score control_node control_status a7_node a7_status "
          "a8_priced a8_joint last_round last_status first_lost_step a9_open sha256", rows)


def shared(n, a, b):
    if not a.size or not b.size:
        return 0
    if b.need <= a.need and b.ban <= a.ban:
        return a.size
    if a.need <= b.need and a.ban <= b.ban:
        return b.size
    return count(n, a.need | b.need, a.ban | b.ban)


def compare_counts(n, control, roots, priced, joint, trace, visits, output):
    """Intersect within A7 seed, then add counts over disjoint seeds."""
    matrix = overlaps(n, roots, control)
    steps = max(map(len, trace.values()))
    stages = {"a7": roots, "a8_priced": priced, "a8_joint": joint}
    for depth in range(1, steps + 1):
        stages[f"a9_{depth}"] = {i: chain[min(depth, len(chain)) - 1].kept for i, chain in trace.items()}
    incoming, results, common = defaultdict(dict), [], []
    for (i, j), size in matrix.items():
        incoming[i][j] = size
    cache = {}

    def stats(i, f):
        key = i, f.size, frozenset(f.need), frozenset(f.ban)
        if key not in cache:
            pieces = {j: shared(n, f, control[j]) for j in incoming[i]} if f.size else {}
            check(sum(pieces.values()) == f.size, "uncovered A7 control intersection")
            inside = sum(k for j, k in pieces.items() if not control[j].rejected)
            held = [t for t in visits[i] if holds(t, f)]
            counts = [f.size, inside, f.size - inside, shared(n, f, priced[i]), shared(n, f, joint[i]),
                      *tally(held)]
            cache[key] = pieces, counts
        return cache[key]

    for stage, seeds in stages.items():
        values = [stats(i, f)[1] for i, f in seeds.items()]
        total = [sum(v) for v in zip(*values, strict=True)]
        results.append([stage, sum(bool(f.size) for f in seeds.values()), *total])
        print(stage, "share of A7", total[0] / results[0][2], "share outside control",
              total[2] / total[0] if total[0] else "-", "starts/outcomes/629", total[-3:])
    columns = "mass control_open control_rejected a8_priced_intersection a8_joint_intersection starts outcomes at629"
    table(output / "stages.tsv", "stage open " + columns, results)
    rounds = []
    for i, chain in trace.items():
        for s in chain:
            r = s.row
            pieces, counts = stats(i, s.kept)
            rounds.append([r["round"], i, r["step"], r["status"], r["mass"], r["max_cells"],
                           s.tested, len(s.added), len(s.banned), *counts])
            if i in FOCUS:
                print("node", i, "step", r["step"], r["status"], "required/forbidden", len(s.added),
                      len(s.banned), "seed share", counts[0] / roots[i].size, "starts/outcomes/629", counts[-3:])
        for j, mass in pieces.items():
            if mass:
                common.append([i, j, int(control[j].rejected), mass])
    table(output / "rounds.tsv", "round seed step status incoming incoming_cells questions required_added "
          "forbidden_added " + columns, rounds)
    table(output / "intersections.tsv", "seed control_node control_rejected intersection", common)


def leaders(panel, prior, folder, trace, visits, output):
    """Compare open mass and chart size. Profile the leaders on both scales."""
    live = {i: t[-1] for i, t in trace.items() if t[-1].kept.size}
    mass = sorted(live, key=lambda i: (-live[i].kept.size, i))
    width = sorted(live, key=lambda i: (-int(live[i].row["max_cells"]), i))
    print("Largest by mass", mass[:5], "largest by chart", width[:5])
    prices = {r["proof"]: r for r in records(folder / "variants.tsv")}
    rankings, candidates = [], []
    questions = menu(prior / "target-d10", panel)
    total = sum(s.kept.size for s in live.values())
    for rank, i in enumerate(mass, 1):
        s = live[i]
        f = s.kept
        row = s.row
        price = prices[row["proof"]]
        mode = price["winner"]
        held = [t for t in visits[i] if holds(t, f)]
        rankings.append([i, row["status"], rank, width.index(i) + 1, f.size, row["max_cells"], row["arity"],
                         row["types"], row["proof"], mode, price["n" + mode], price["d" + mode], *tally(held)])
        if rank <= 5:
            print("Mass rank", rank, "node", i, "share", f.size / total)
        if i not in mass[:3] + width[:3]:
            continue
        tests = list(options(panel, questions, f.need, f.ban, f.size))
        if not tests:
            candidates.append([i, 0, 0, *(["-"] * 7)])
            continue
        # Diagnostic only. No new bounds are applied to these branches.
        q, yes, a, b = max(tests, key=lambda t: min(t[1], f.size - t[1]))
        candidates.append([i, len(tests), sum(x.binary for x, *_ in tests), q.site, q.states, int(q.binary),
                           yes, f.size - yes, a.max_cells, b.max_cells])
    table(output / "leaders.tsv", "seed status mass_rank cells_rank mass max_cells arity types proof winner "
          "bound_n bound_d starts outcomes at629", rankings)
    table(output / "opportunities.tsv", "seed questions binary site states is_binary yes_mass no_mass "
          "yes_cells no_cells", candidates)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("run", "prior", "a8", "a9", "output"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    source, a8, a9 = (p / "target-d10" for p in (args.prior, args.a8, args.a9))
    digest = sha256((source / "RESULT.json").read_bytes() + (source / "adaptive.tsv").read_bytes())
    report = data(a9 / "propagation.json")
    for record in (data(a8 / "extension.json"), report):
        compare(record, dict(source_sha256=data(source / "RESULT.json")["source_sha256"], ceiling=628,
                             conditional=True, premise_sha256=digest.hexdigest()), "d10 premise")
    compare(report, dict(focus=",".join(map(str, FOCUS)), pair_focus=""), "d10 focus")
    if report.get("common_rejected"):
        print("The global price rejects every residual candidate. Tables precede this check.")
    _, columns, _, _, _ = dataset(args.run / "search/warm/original/search/source.pb", source)
    panel = Panel(columns)
    control, roots, trials = observations(args.run, args.prior, panel)
    visits = defaultdict(list)
    for t in trials:
        if t["a7_status"] == "open":
            visits[t["a7"]].append(t)
    priced, joint = baseline(panel, args.prior, a8, roots)
    trace = history(panel, a9, roots, report)
    args.output.mkdir()
    labels(trials, priced, joint, trace, args.output)
    compare_counts(panel.n, control, roots, priced, joint, trace, visits, args.output)
    leaders(panel, args.prior, a9, trace, visits, args.output)


if __name__ == "__main__":
    main()
