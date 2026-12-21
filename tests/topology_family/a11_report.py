"""Summarize A11 through A13 policies and intersect surviving named tree families.

Run after a11_audit.sh with A10_RUN A11_RUN AUDIT_DIR REPORT_DIR.
Each policy continues the same pinned A10 input independently. Compare the
resulting disjoint unions by mask intersection within each original box.
For a12_audit.sh use --continued A11_RUN A12_RUN AUDIT_DIR REPORT_DIR.
For A13 use --a13 A12_RUN A13_RUN AUDIT_DIR REPORT_DIR. Put a13_audit.sh
under AUDIT_DIR/common and the d6 audits under AUDIT_DIR/{main,all}/d6.
"""

import argparse
from collections import defaultdict
from pathlib import Path
import shutil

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
CONTINUED = {"main": CASES, "sample": ("d2",), "support": ("d2",), "joint": ("d2",),
             **{p: ("d10",) for p in ("first", "second", "balanced", "fixed", "split", "chart")}}
CONTINUED_CAPS = dict(d2=25, d5=1, d6=8, d7=2, d8=1, d10=26)
A13 = {"main": CASES, "all": ("d6",), "chain": ("d2", "d10"), "targeted": ("d2", "d10"),
       **{p: ("d2",) for p in ("sample", "one", "chart", "short")},
       **{p: ("d10",) for p in ("priority", "pairs", "full", "absence", "narrow", "broad")}}
A13_CAPS = dict(d2=10, d5=1, d6=8, d7=2, d8=1, d10=26)
A13_OVERRIDES = {("d2", "main"): 64, ("d2", "chart"): 4, ("d2", "chain"): 8, ("d2", "short"): 8,
                 ("d6", "all"): 95, ("d10", "chain"): 55, ("d10", "narrow"): 55,
                 ("d10", "full"): 80, ("d10", "broad"): 185}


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


def signals(run, case, policy, selected, continued):
    """Keep the per-answer price receipts for the tested single questions."""
    roots = {v["parent"]: v for v in selected}
    values = {r["proof"]: r for r in records(run / "variants.tsv")}
    for row in records(run / "trials.tsv"):
        if row["second_site"] != "0":
            continue
        if case == "d10" and not continued and row["first_site"] not in ("525", "319"):
            continue
        root = roots[row["parent"]]
        for bit, answer in ((0, "yy"), (2, "ny")):
            i = row[answer + "_proof"]
            rec = values[i]
            yield [case, policy, root["seed"], root["box"], row["test"], row["first_site"],
                   row["first_states"], "yes" if not bit else "no", i,
                   int(bool(int(row["rejected"]) & (1 << bit))), MODES[int(rec["winner"])],
                   *(rec[k + str(j)] for j in range(4) for k in ("n", "d")), row[answer + "_mass"]]


def compact(path, inputs, keep):
    header = inputs[0][1].read_text().splitlines()[0]
    rows = []
    for policy, source in inputs:
        for r in records(source):
            check(list(r) == header.split(), f"bad columns in {source}")
            if keep(r):
                rows.append([policy, *r.values()])
    table(path, "policy " + header, rows)


def pass_totals(policy, tracking, initial, remaining):
    rows = records(tracking / "protection.tsv")
    if not rows:
        return []
    def total(key):
        return sum(int(r[key]) for r in rows)
    untouched = initial - total("repriced")
    check(untouched + total("final") == remaining, "d10 final pass count")
    return [[policy, *[total(k) for k in ("menu", "order", "first", "first_work", "extra", "extra_work",
                                          "finish", "spent")],
             *[ratio(untouched + total(k), initial) for k in ("protected", "probed", "final")]]]


def reductions(folder, case, policy, selected, n):
    """Recount after each new cut. Multiple trials can exclude the same trees."""
    from pair_residual import survivors
    from resumed_common import failed
    tests = defaultdict(list)
    for row in records(folder / "trials.tsv"):
        tests[row["parent"]].append(row)
    boxes = {r["id"]: r for r in records(folder / "boxes.tsv")}
    for v in selected:
        if not int(v["tests"]) or v["mode"] == "split":
            continue
        need, ban = constraints(boxes[v["parent"]], n)
        amount = int(v["initial"])
        spent = int(v["setup"])
        clauses = set()
        for r in tests[v["parent"]]:
            spent += int(r["work"])
            if not int(r["rejected"]):
                continue
            clauses.update(frozenset(-x for x in cell) for _, cell in failed(r))
            left = sum(size for _, _, size in survivors(n, need, ban, clauses))
            check(0 <= left <= amount, "trial increased family")
            if left < amount:
                yield [case, policy, v["seed"], v["box"], r["test"], r["first_site"], r["first_states"],
                       r["second_site"], r["second_states"], r["rejected"], spent, ratio(left, amount),
                       ratio(left, v["initial"]), amount - left]
            amount = left
        check(amount == int(v["residual"]) + int(v["children_rejected"]), "wrong trial intersection")


def main(prior, run, audits, dest, continued=False, a13=False):
    policies, caps = POLICIES, CAPS
    old_id, new_id, prefix = "a10", "a11", "resumed"
    continued = continued or a13
    if continued:
        from continued import PASSES, generations, source
        policies, caps = (A13, A13_CAPS) if a13 else (CONTINUED, CONTINUED_CAPS)
        prefix, old_id, new_id = generations(continued, a13)
    receipts_root = audits / "common" if a13 else audits
    dest.mkdir(parents=True, exist_ok=True)
    stats, targets, leaders, metrics, comparisons, modes = [], [], [], [], [], []
    outputs, merged, receipts = {}, defaultdict(list), []
    counters, splits, phases, cuts = [], [], [], []
    for policy, cases in policies.items():
        current = run if policy == "main" else run / policy
        costs_by_name = {tag: row for tag, _, *row in costs(current)}
        check(set(costs_by_name) == set(map(name, cases)), f"missing metrics for {policy}")
        for case in cases:
            tag = name(case)
            folder, before = current / tag, source(prior, case, a13) if continued else prior / tag
            audit = receipts_root / policy / case
            for file in ("RESULT.json", "binary.tsv", "joint.tsv", "hierarchy.tsv", "profiles.tsv"):
                check((folder / file).read_bytes() == (before / file).read_bytes(), f"changed {tag} {file}")
            n = data(folder / "RESULT.json")["leaves"]
            old = data(before / "disjoint.json")
            result = data(folder / "disjoint.json")
            prices = data(audit / f"{prefix}-prices-{case}.json")
            common, = records(audit / f"{prefix}-summary.tsv")
            visits = records(audit / f"{case}-{prefix}.tsv")
            origins = {v["box"]: v["seed"] for v in visits}
            initial, remaining = int(result["initial"]), int(result["residual"])
            check(old["residual"] == result["initial"] == common[old_id + "_residual"] and
                  prices["residual"] == result["residual"] == common[new_id + "_residual"] and
                  old["open"] == prices[old_id + "_prices_matched"] == len(visits) and
                  prices["total"]["proofs"] == result["proofs"], f"{policy} {case} totals")
            actual = costs_by_name[tag]
            cap = {"full": 15, "joint": 33}.get(policy, caps[case]) * 10**9
            if a13:
                cap = A13_OVERRIDES.get((case, policy), caps[case]) * 10**9
            check(max(actual[0], actual[3]) <= cap, f"above hard cap at {policy} {case}")
            metrics.append([case, policy, cap, *actual])
            selected = [v for v in visits if v["mode"] != "carry"]
            if selected and case != "d2":
                receipts.extend(signals(folder, case, policy, selected, continued))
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
                          result["max_cells"], result.get("score", "-"), result.get("trees", "-"), remaining,
                          *([len(records(folder / "absence.tsv")) if "absence_prefix" in result else 0,
                             result.get("profile_upper", "-"), result.get("optimal_upper", "-")] if a13 else [])])
            for v in selected:
                targets.append([case, policy, *[v[k] for k in (
                    "box", "seed", "mode", "questions", "tests", "stopped", "closed", "fresh_clauses", "final",
                    "open", "allowance", "setup", "trials", "finish", "spent", "carry", "debt")],
                    ratio(v["initial"], initial), ratio(v["residual"], v["initial"]),
                    ratio(v["residual"], remaining), v["max_cells"], v["initial"], v["residual"],
                    *([v[key] for key in PASSES[1:]] if continued else [])])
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
            if not a13 and case == "d10" and policy in ("priority", "early"):
                check(outputs[case, policy] == outputs[case, "fixed"], "changed fixed-credit language")
            if policy != "main":
                base, other = outputs[case, "main"]
                both = overlap(n, other, groups)
                check(0 <= both <= min(base, remaining) and base + remaining - both <= initial,
                      "invalid policy overlap")
                if policy == "joint":
                    # Check all repriced children of these disjoint target lists.
                    support, right = outputs[case, "support"]
                    check(remaining == overlap(n, other, right) == base + support - initial and
                          both == overlap(n, right, groups) == remaining,
                          "joint run differs from the intersection")
                comparisons.append([case, policy, ratio(both, base), ratio(both, remaining),
                                    base - both, remaining - both, both])
            for key in ("mass", "max_cells"):
                for rank, (i, box) in enumerate(sorted(live.items(), key=lambda p: -int(p[1][key]))[:5], 1):
                    leaders.append([case, policy, key, rank, origins[box["seed"]], box["seed"], i,
                                    ratio(box["mass"], remaining), box["max_cells"], box["mass"]])
            for kind in ("summary", "changes", "evidence", "witnesses", "controls", "support"):
                if policy == "main" or kind in ("summary", "changes", "evidence") or (
                        continued and kind == "witnesses" and case == "d2"):
                    merged[kind].append((policy, audit / f"{prefix}-{kind}.tsv"))
            if continued:
                counters.append((policy, audit / "continued-counterexamples.tsv"))
                cuts.extend(reductions(folder, case, policy, selected, n))
            if case == "d10":
                tracking = audit / "tracking"
                last = records(tracking / "stages.tsv")[-1]
                check(last["stage"] == new_id and int(last["mass"]) == remaining, "d10 tracking")
                if continued:
                    phases.extend(pass_totals(policy, tracking, initial, remaining))
                    splits.append((policy, tracking / "split.tsv"))
                    merged["d10-protection"].append((policy, tracking / "protection.tsv"))
                if policy == "main":
                    shutil.copytree(tracking, dest / "d10", dirs_exist_ok=True)
                for kind in ("stages", "closures", "priority"):
                    merged["d10-" + kind].append((policy, tracking / f"{kind}.tsv"))
            if policy in ("main", "full", "early", "joint", "broad", "all"):
                shutil.copyfile(folder / "disjoint.json", dest / f"{case}-{policy}.json")
    local = "conditional-audit.tsv" if continued else "local-audit.tsv"
    shutil.copyfile(audits / "main/d6" / local, dest / local)
    if a13:
        for kind in ("optimization", "grammar", "junction-audit"):
            combine(dest / f"d6-{kind}.tsv",
                    [(p, audits / p / "d6" / f"{kind}.tsv") for p in ("main", "all")], True)
        compact(dest / "counterexamples.tsv", counters,
                lambda r: min(int(r["a12_boxes"]), int(r["a13_boxes"])) <= (3 if r["case"] == "d2" else 2))
    elif continued:
        from parent_profiles import optimization_bound
        shutil.copyfile(run / "plan-d6/inside.tsv", dest / "inside.tsv")
        optimization_bound(run / "plan-d6", dest)
        compact(dest / "counterexamples.tsv", counters,
                lambda r: min(int(r["a11_boxes"]), int(r["a12_boxes"])) <= 2)
        compact(dest / "d10-split.tsv", splits, lambda r: r["selected"] == "1")
        # Both selectors must rank exactly the same two-sided menu.
        split_files = dict(splits)
        balanced = records(split_files["split"])
        directed = records(split_files["chart"])
        ranking = "a7_node a11_box site states binary balance_rank chart_rank parent_cells yes_cells no_cells"
        def chart_rows(rows):
            return [[row[k] for k in ranking.split()] for row in rows]
        check(balanced and chart_rows(balanced) == chart_rows(directed), "different d10 split menus")
        table(dest / "d10-ranking.tsv", ranking, chart_rows(balanced))
    if continued:
        table(dest / "reductions.tsv", f"case policy a7_seed {old_id}_box test first_site first_states second_site "
              "second_states rejected setup_plus_trials retained_step retained_box removed", cuts)
        table(dest / "d10-passes.tsv", "policy menu order first first_work extra extra_work finish spent "
              "after_protected after_probes after_repricing", phases)
    for kind, inputs in merged.items():
        combine(dest / (kind + ".tsv"), inputs, any(p != "main" for p, _ in inputs))
    table(dest / "campaign.tsv", "case policy ceiling roots open a7_seeds tests direct_closures proofs setup "
          "trials finish spent work credits required forbidden retained chart_reduction max_cells score "
          "trees residual" + (" prefix_proofs profile_upper optimal_upper" if a13 else ""), stats)
    table(dest / "targets.tsv", f"case policy {old_id}_box a7_seed mode questions tests stopped closed clauses "
          "children open allowance setup trials finish spent carry debt initial_share retained final_share "
          "max_cells initial residual" + (" " + " ".join(PASSES[1:]) if continued else ""), targets)
    table(dest / "metrics.tsv", "case policy cap work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", metrics)
    table(dest / "modes.tsv", "case policy stage mode proofs wins ties rejected mode_rejections "
          "additional_rejections", modes)
    table(dest / "leaders.tsv", f"case policy by rank a7_seed {old_id}_box {new_id}_box share max_cells mass", leaders)
    table(dest / "overlap.tsv", "case other fraction_of_main fraction_of_other main_only other_only both",
          comparisons)
    table(dest / "answers.tsv", f"case policy a7_seed {old_id}_box test site states answer proof rejected winner "
          "base_n base_d pooled_n pooled_d triangles_n triangles_d combined_n combined_d mass", receipts)
    print(len(stats), "plans,", sum(row[6] for row in stats), "trials,", sum(row[8] for row in stats), "proofs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("prior", "run", "audits", "dest"):
        parser.add_argument(arg, type=Path)
    from continued import add_generation_options
    add_generation_options(parser)
    main(**vars(parser.parse_args()))
