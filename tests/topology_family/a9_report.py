"""Summarize verified fixed points and compare work with the one-step policy.

python3 -B tests/topology_family/a9_report.py A7_RUN A8_RUN A9_RUN MATCHED_RUN AUDIT_DIR REPORT_DIR
"""

from collections import defaultdict
from decimal import Decimal
from pathlib import Path
import sys

from a6_report import CASES, costs, name, ratio as fraction, records
from best import MODES, literal
from campaign import check, data, table
from wide import price_rows


def ratio(a, b):
    return fraction(a, b) if int(a) else "0"


def rates(old, mass, work):
    # Take the log before rounding. D2 has hundreds of digits and d10
    # has more than six hundred. A ratio in floating point can overflow.
    reduction = (Decimal(old) / Decimal(mass)).ln() / Decimal(2).ln()
    return [ratio(mass, old), f"{reduction:.10f}", f"{reduction * 10**9 / work:.10f}"]


def snapshot(groups, stage):
    """Stop each seed at the same policy boundary, regardless of iteration count."""
    live = []
    for seed, path in groups.items():
        first = path[0]
        if stage == "roots":
            row = first
            value = 0 if row["rejected"] == "1" else int(row["mass"])
        elif stage == "one_pass":
            row = first
            value = int(row["mass"] if row["stage"] == "pair" else row["kept"])
        elif stage == "singles":
            row = next((r for r in path if r["stage"] == "pair"), path[-1])
            value = int(row["mass"] if row["stage"] == "pair" else row["kept"])
        else:
            row = path[-1]
            value = int(row["kept"])
        if value:
            if value != int(row["mass"]):
                # The next root supplies a fresh profile before pricing.
                row = path[int(row["step"])]
                check(int(row["mass"]) == value, "wrong boundary mass")
            live.append((seed, value, int(row["max_cells"])))
    return live


def pair_evidence(case, folder, ledger, prices, questions):
    """List all partners that independently disprove an answer at a pair step."""
    by_id = {(r["round"], r["index"]): r for r in questions}
    for row in records(folder / "cross.tsv"):
        i = row["round"]
        parent = ledger[int(i) - 1]
        for side in ("first", "second"):
            q = by_id[i, row[side]]
            partner = by_id[i, row["second" if side == "first" else "first"]]
            for value, cut in (("y", "cut_yes"), ("n", "cut_no")):
                if q[cut] == "0":
                    continue
                evidence = []
                for other in ("y", "n"):
                    cell = value + other if side == "first" else other + value
                    p = int(row[cell + "_proof"])
                    if not p:
                        evidence.extend([0, "-", "-"])
                        continue
                    if not int(row["rejected"]) & (1 << ("yy", "yn", "ny", "nn").index(cell)):
                        break
                    price = prices[p - 1]
                    mode = price["winner"]
                    evidence.extend([p, price["n" + mode], price["d" + mode]])
                else:
                    yield [case, parent["seed"], i, q["site"], q["states"], value, partner["site"],
                           partner["states"], *evidence]


def compare_roots(previous, paths, prices):
    """best.py checks mode zero against A7. The other modes have A8 receipts."""
    roots = (r for r in records(previous / "families.tsv") if r["parent"] == "0")
    pooled, triangle, wide = (price_rows(previous / (f + ".tsv")) for f in ("pooled", "triangles", "wide"))
    combined = list(wide)
    for r, p, t, seed in zip(roots, pooled, triangle, paths, strict=True):
        check(int(r["seed"]) == seed, "A8 seed order")
        price = prices[int(paths[seed][0]["proof"]) - 1]
        for i, raw in zip("123", (p, t, combined[int(r["proof"]) - 1])):
            check(literal(raw) == (int(price["n" + i]), int(price["d" + i])), "changed A8 root price")


def check_matched(folder, before, paths, report):
    """Dropping the extra targets and pair passes must recover the matched run."""
    focus = set(map(int, before["focus"].split(",")))
    check(report["focus"] == before["focus"] and not report["pair_focus"] and
          not report["pairs"] and report["premise_sha256"] == before["premise_sha256"],
          "unmatched premises or focus list")
    expected = []
    for seed, path in paths.items():
        for r in path:
            row = r.copy()
            if seed not in focus and row["rejected"] == "0":
                row.update(stage="root", status="carried", kept=row["mass"], removed="0")
            elif row["stage"] == "pair":
                row.update(stage="single", status="fixed", kept=row["mass"], removed="0")
            expected.append(row)
            if row["status"] != "reduce":
                break
    for left, right in zip(expected, records(folder / "rounds.tsv"), strict=True):
        check(all(left[k] == right[k] for k in left if k not in ("round", "proof")), "mismatched paths")
    live = [r for r in expected if r["status"] in ("carried", "fixed")]
    check(len(live) == report["open"] and len(expected) == report["rounds"] and
          sum(int(r["kept"]) for r in live) == int(report["residual"]), "mismatched terminals")


def compare(case, previous, current, matched, paths, stages, efficiency, leaders):
    tag = name(case)
    before = data(previous / tag / "extension.json")
    now = data(current / tag / "propagation.json")
    control = data(matched / tag / "propagation.json")
    check_matched(matched / tag, before, paths, control)
    initial = sum(int(path[0]["mass"]) for path in paths.values())
    joint = next(int(r["mass"]) for r in records(Path(__file__).resolve().parents[2] /
                 "publication/A8-B8/policies.tsv") if r["case"] == case and r["policy"] == "joint")
    prior = int(before["residual"])
    for stage in ("roots", "one_pass", "singles", "final"):
        live = snapshot(paths, stage)
        total = sum(v for _, v, _ in live)
        extent = max(c for _, _, c in live)
        check(total <= initial, "larger than input")
        if stage == "one_pass":
            check(total <= joint, "first sweep missed A8 exclusions")
        stages.append([case, stage, len(live), extent, ratio(total, initial), ratio(total, prior),
                       ratio(total, joint), total])
    check((len(live), total, extent) == (now["open"], int(now["residual"]), int(now["max_cells"])),
          f"terminal summary differs for {case}")
    for mode, directory, stats in (("A8", previous, before), ("matched", matched, control), ("A9", current, now)):
        work = data(directory / "metrics" / f"{tag}.json")["work"]
        cost = stats["pricing_work"]
        count = int(stats["residual"])
        efficiency.append([case, mode, work, cost, *rates(initial, count, work), stats["max_cells"],
                           stats["open"], ratio(count, prior), count])
    for label, field in (("mass", 1), ("max_cells", 2)):
        for rank, (seed, size, cells) in enumerate(sorted(live, key=lambda x: -x[field])[:5], 1):
            last = paths[seed][-1]
            leaders.append([case, label, rank, seed, last["round"], last["status"], last["arity"],
                            last["types"], cells, ratio(size, total), ratio(total - size, total)])


def main(prior, previous, current, matched, audits, dest):
    dest.mkdir(parents=True, exist_ok=True)
    stats, bounds, progress, stages, efficiency, leaders, facts, partners = [], [], [], [], [], [], [], []
    for case in CASES:
        tag = name(case)
        folder = current / tag
        original = data(prior / tag / "adaptive.json")
        result = data(folder / "propagation.json")
        audit = data(audits / f"best-{case}.json")
        ledger = records(audits / f"{case}-propagation.tsv")
        prices = records(folder / "variants.tsv")
        check(len(prices) == result["proofs"] == audit["total"]["proofs"] and
              len(ledger) == result["rounds"], "audit size mismatch")
        paths = defaultdict(list)
        for row, counts in zip(records(folder / "rounds.tsv"), ledger, strict=True):
            seed = int(row["seed"])
            paths[seed].append(row)
            check(all(row[k] == counts[k] for k in ("round", "seed", "status", "kept", "removed")),
                  "wrong round audit")
            if str(seed) in result["focus"].split(","):
                price = prices[int(row["proof"]) - 1]
                index = price["winner"]
                progress.append([case, seed, row["round"], row["step"], row["stage"], row["status"],
                                 counts["questions"], counts["pairs"], counts["forced_present"],
                                 counts["forced_absent"], ratio(row["kept"], row["mass"]),
                                 ratio(row["kept"], paths[seed][0]["mass"]), row["max_cells"],
                                 MODES[int(index)], price["n" + index], price["d" + index]])
        compare_roots(previous / tag, paths, prices)
        questions = records(folder / "deductions.tsv")
        partners.extend(pair_evidence(case, folder, ledger, prices, questions))
        for q in questions:
            if q["cut_yes"] == q["cut_no"] == "0":
                continue
            row = ledger[int(q["round"]) - 1]
            if row["stage"] == "pair" or row["seed"] in ("53", "150", "36", "289", "160", "176", "84"):
                facts.append([case, row["seed"], row["step"], row["stage"], q["index"], q["site"],
                              q["states"], q["binary"], q["cut_yes"], q["cut_no"], q["mask"]])
        check(len(paths) == result["roots"], "missing roots")
        if result["partitioned"]:
            check((result["trees"], result["score"]) == (original["trees"], original["score"]),
                  "changed control")
        else:
            check(sum(int(p[0]["mass"]) for p in paths.values()) == int(original["residual"]),
                  "changed A7 partition")
            compare(case, previous, current, matched, paths, stages, efficiency, leaders)
        for stage, record in {"all": audit["total"], **audit["stages"]}.items():
            bounds.append([case, stage, record["proofs"], record["work"], record["rejected"],
                           record["ties"], *(record[field][mode] for field in ("winners", "mode_rejections")
                                             for mode in MODES)])
        global_bound = audit["common"]
        stronger = only_combined = 0
        for price in prices:
            w = price["winner"]
            stronger += (int(price["n" + w]) * int(price["d3"]) > int(price["n3"]) * int(price["d" + w]))
            modes = [i for i in "0123" if not int(price["d" + i]) or
                     int(price["n" + i]) > result["ceiling"] * int(price["d" + i])]
            only_combined += modes == ["3"]
        stats.append([case, result["ceiling"], original["open"], *(result[k] for k in (
            "roots", "rounds", "questions", "pairs", "cuts", "reductions", "proofs", "open",
            "common_required", "common_forbidden")), global_bound["numerator"], global_bound["denominator"],
            ratio(result["residual"], original["residual"]), result.get("score", "-"), result.get("trees", "-"),
            stronger, only_combined])

    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", costs(current))
    table(dest / "matched-metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", costs(matched))
    table(dest / "campaign.tsv", "case ceiling a7_open roots rounds questions pairs cuts reductions proofs open "
          "common_required common_forbidden common_n common_d retained score trees stronger_than_combined "
          "only_combined_excludes", stats)
    table(dest / "modes.tsv", "case stage proofs pricing_work rejected ties base pooled triangles combined "
          "base_rejected pooled_rejected triangles_rejected combined_rejected", bounds)
    table(dest / "progress.tsv", "case seed round step stage status questions pairs forced_present forced_absent "
          "fraction_of_step fraction_of_seed max_cells mode numerator denominator", progress)
    table(dest / "stages.tsv", "case stage open max_cells relative_a7 relative_a8 relative_a8_joint mass", stages)
    table(dest / "efficiency.tsv", "case policy work pricing_work relative_a7 log2_reduction "
          "log2_reduction_per_billion_work max_cells open relative_a8 mass", efficiency)
    table(dest / "leaders.tsv", "case by rank seed round status arity types max_cells share outside", leaders)
    table(dest / "selected-decisions.tsv", "case seed step stage index site states binary cut_yes cut_no mask", facts)
    table(dest / "pair-evidence.tsv", "case seed round site states excluded partner_site partner_states "
          "partner_yes_proof yes_n yes_d partner_no_proof no_n no_d", partners)


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
