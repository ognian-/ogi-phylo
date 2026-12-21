"""Summarize A11 policies and intersect their surviving named tree families.

Run after a11_audit.sh with A10_RUN A11_RUN AUDIT_DIR REPORT_DIR.
Each policy continues the same pinned A10 input independently. Compare the
resulting disjoint unions by mask intersection within each original box.
"""

from collections import defaultdict
from pathlib import Path
import shutil
import sys

from a6_report import CASES, costs, name, records
from a9_report import ratio
from best import MODES
from boxes import constraints
from campaign import check, data, table
from pair_residual import count
from resumed import terminals


POLICIES = {"main": CASES, "fixed": ("d2", "d10"), "priority": ("d2", "d10"),
            "balanced": ("d2", "d10"), "full": ("d2",), "split": ("d6",), "chart": ("d10",), "early": ("d10",)}
CAPS = dict(d2=8, d5=1, d6=6, d7=2, d8=1, d10=20)


def overlap(n, left, right):
    """No double counting. Each tree belongs to at most one pair."""
    shared = 0
    for seed in left.keys() & right.keys():
        a, b = left[seed], right[seed]
        if a == b:
            shared += sum(v for _, _, v in a)
        else:
            shared += sum(count(n, x | u, y | v) for x, y, _ in a for u, v, _ in b)
    return shared


def combine(path, inputs, label):
    columns = None
    rows = []
    for policy, source in inputs:
        header, *body = source.read_text().splitlines()
        if columns is None:
            columns = header
        check(columns == header, f"incompatible {path.name} columns")
        prefix = [policy] if label else []
        for line in body:
            fields = line.split("\t")
            if path.name != "d10-priority.tsv" or fields[2] != "carry":
                rows.append(prefix + fields)
    table(path, ("policy " if label else "") + columns, rows)


def signals(run, case, policy, selected):
    """Keep the per-answer price receipts for the tested single questions."""
    roots = {v["parent"]: v for v in selected}
    values = {r["proof"]: r for r in records(run / "variants.tsv")}
    for row in records(run / "trials.tsv"):
        if row["second_site"] != "0":
            continue
        if case == "d10" and row["first_site"] not in ("525", "319"):
            continue
        root = roots[row["parent"]]
        for bit, answer in ((0, "yy"), (2, "ny")):
            i = row[answer + "_proof"]
            rec = values[i]
            yield [case, policy, root["seed"], root["box"], row["test"], row["first_site"],
                   row["first_states"], "yes" if not bit else "no", i,
                   int(bool(int(row["rejected"]) & (1 << bit))), MODES[int(rec["winner"])],
                   *(rec[k + str(j)] for j in range(4) for k in ("n", "d")), row[answer + "_mass"]]


def main(prior, run, audits, dest):
    dest.mkdir(parents=True, exist_ok=True)
    stats, targets, leaders, metrics, comparisons, modes = [], [], [], [], [], []
    outputs, merged, receipts = {}, defaultdict(list), []
    for policy, cases in POLICIES.items():
        current = run if policy == "main" else run / policy
        costs_by_name = {tag: row for tag, _, *row in costs(current)}
        check(set(costs_by_name) == set(map(name, cases)), f"missing metrics for {policy}")
        for case in cases:
            tag = name(case)
            folder, before = current / tag, prior / tag
            audit = audits / policy / case
            for file in ("RESULT.json", "binary.tsv", "joint.tsv", "hierarchy.tsv", "profiles.tsv"):
                check((folder / file).read_bytes() == (before / file).read_bytes(), f"changed {tag} {file}")
            n = data(folder / "RESULT.json")["leaves"]
            old = data(before / "disjoint.json")
            result = data(folder / "disjoint.json")
            prices = data(audit / f"resumed-prices-{case}.json")
            common, = records(audit / "resumed-summary.tsv")
            visits = records(audit / f"{case}-resumed.tsv")
            origins = {v["box"]: v["seed"] for v in visits}
            initial, remaining = int(result["initial"]), int(result["residual"])
            check(old["residual"] == result["initial"] == common["a10_residual"] and
                  prices["residual"] == result["residual"] == common["a11_residual"] and
                  old["open"] == prices["a10_prices_matched"] == len(visits) and
                  prices["total"]["proofs"] == result["proofs"], f"{policy} {case} totals")
            actual = costs_by_name[tag]
            cap = (15 if policy == "full" else CAPS[case]) * 10**9
            check(max(actual[0], actual[3]) <= cap, f"above hard cap at {policy} {case}")
            metrics.append([case, policy, cap, *actual])
            selected = [v for v in visits if v["mode"] != "carry"]
            if selected and case != "d2":
                receipts.extend(signals(folder, case, policy, selected))
            timed = [v for v in selected if v["mode"] in ("limited", "pair") and result["probe_work"]]
            spent = sum(int(v["spent"]) for v in selected)
            check(spent <= actual[0], "target charges exceed full work")
            stats.append([case, policy, result["ceiling"], result["roots"], result["open"],
                          len({v["seed"] for v in visits if int(v["open"])}), result["tests"],
                          sum(int(v["closed"]) for v in visits), result["proofs"],
                          sum(int(v["setup"]) for v in selected), prices["trial_work"],
                          sum(int(v["finish"]) for v in selected), spent, actual[0],
                          len(timed) * result["probe_work"], result["common_required"], result["common_forbidden"],
                          ratio(remaining, initial), ratio(old["max_cells"], result["max_cells"]),
                          result["max_cells"], result.get("score", "-"), result.get("trees", "-"), remaining])
            for v in selected:
                targets.append([case, policy, *[v[k] for k in (
                    "box", "seed", "mode", "questions", "tests", "stopped", "closed", "fresh_clauses", "final",
                    "open", "allowance", "setup", "trials", "finish", "spent", "carry", "debt")],
                    ratio(v["initial"], initial), ratio(v["residual"], v["initial"]),
                    ratio(v["residual"], remaining), v["max_cells"], v["initial"], v["residual"]])
            for stage, detail in [("total", prices["total"]), *sorted(prices["stages"].items())]:
                for mode, wins in sorted(detail["winners"].items()):
                    modes.append([case, policy, stage, mode, detail["proofs"], wins, detail["ties"],
                                  detail["rejected"], detail["mode_rejections"][mode],
                                  detail["extra_rejections"][mode]])
            groups = defaultdict(list)
            live = terminals(folder)
            for box in live.values():
                groups[box["seed"]].append((*constraints(box, n), int(box["mass"])))
            outputs[case, policy] = remaining, groups
            if case == "d10" and policy in ("priority", "early"):
                check(outputs[case, policy] == outputs[case, "fixed"], "changed fixed-credit language")
            if policy != "main":
                base, other = outputs[case, "main"]
                both = overlap(n, other, groups)
                check(0 <= both <= min(base, remaining) and base + remaining - both <= initial,
                      "invalid policy overlap")
                comparisons.append([case, policy, ratio(both, base), ratio(both, remaining),
                                    base - both, remaining - both, both])
            for key in ("mass", "max_cells"):
                for rank, (i, box) in enumerate(sorted(live.items(), key=lambda p: -int(p[1][key]))[:5], 1):
                    leaders.append([case, policy, key, rank, origins[box["seed"]], box["seed"], i,
                                    ratio(box["mass"], remaining), box["max_cells"], box["mass"]])
            for kind in ("summary", "changes", "evidence", "witnesses", "controls", "support"):
                if policy == "main" or kind in ("summary", "changes", "evidence"):
                    merged[kind].append((policy, audit / f"resumed-{kind}.tsv"))
            if case == "d10":
                tracking = audit / "tracking"
                last = records(tracking / "stages.tsv")[-1]
                check(last["stage"] == "a11" and int(last["mass"]) == remaining, "d10 tracking")
                if policy == "main":
                    shutil.copytree(tracking, dest / "d10", dirs_exist_ok=True)
                for kind in ("stages", "closures", "priority"):
                    merged["d10-" + kind].append((policy, tracking / f"{kind}.tsv"))
            if policy in ("main", "full", "early"):
                shutil.copyfile(folder / "disjoint.json", dest / f"{case}-{policy}.json")
    shutil.copyfile(audits / "main/d6/local-audit.tsv", dest / "local-audit.tsv")
    for kind, inputs in merged.items():
        combine(dest / (kind + ".tsv"), inputs, any(p != "main" for p, _ in inputs))
    table(dest / "campaign.tsv", "case policy ceiling roots open a7_seeds tests direct_closures proofs setup "
          "trials finish spent work credits required forbidden retained chart_reduction max_cells score "
          "trees residual", stats)
    table(dest / "targets.tsv", "case policy a10_box a7_seed mode questions tests stopped closed clauses "
          "children open allowance setup trials finish spent carry debt initial_share retained final_share "
          "max_cells initial residual", targets)
    table(dest / "metrics.tsv", "case policy cap work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", metrics)
    table(dest / "modes.tsv", "case policy stage mode proofs wins ties rejected mode_rejections "
          "additional_rejections", modes)
    table(dest / "leaders.tsv", "case policy by rank a7_seed a10_box a11_box share max_cells mass", leaders)
    table(dest / "overlap.tsv", "case other fraction_of_main fraction_of_other main_only other_only both",
          comparisons)
    table(dest / "answers.tsv", "case policy a7_seed a10_box test site states answer proof rejected winner "
          "base_n base_d pooled_n pooled_d triangles_n triangles_d combined_n combined_d mass", receipts)
    print(len(stats), "plans,", sum(row[6] for row in stats), "trials,", sum(row[8] for row in stats), "proofs")


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
