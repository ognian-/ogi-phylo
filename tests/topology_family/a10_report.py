"""Summarize A10 mass conservation, selected questions and trial costs.

python3 -B tests/topology_family/a10_report.py A9_RUN A10_RUN AUDIT_DIR REPORT_DIR
Run boxes.py, box_prices.py and box_common.py first.
"""

from collections import defaultdict
from decimal import Decimal
from pathlib import Path
import sys

from a6_report import CASES, costs, name, records
from a9_report import ratio
from best import MODES
from boxes import CELLS, constraints
from campaign import check, data, table
from pair_residual import survivors


SOURCE = Path(__file__).resolve().parents[2] / "publication/A9-B9"


def inherited_controls(case, previous, current, boxes):
    """Match the published A9 diagnostic down to every mask and box order."""
    for f in ("RESULT.json", "binary.tsv", "hierarchy.tsv", "joint.tsv", "profiles.tsv"):
        check((previous / f).read_bytes() == (current / f).read_bytes(), f"changed {case} {f}")
    old = {r["seed"]: r for r in records(previous / "rounds.tsv") if int(r["kept"])}
    expected = defaultdict(list)
    for r in records(SOURCE / "pair-boxes.tsv"):
        if r["case"] == case:
            expected[r["seed"]].append(r)
    for seed, rows in expected.items():
        subset = [r for r in boxes if r["parent"] == "0" and r["seed"] == seed]
        for x, y in zip(rows, subset, strict=True):
            check(x["mass"] == y["mass"], "changed diagnostic mass")
            for k in ("required", "forbidden"):
                def values(text):
                    return set() if text == "-" else set(text.split(","))
                check(values(old[seed][k]) | values(x["added_" + k]) == values(y[k]), "changed diagnostic mask")
    return sum(map(len, expected.values()))


def prefixes(case, n, seed, parent, trials, ledger):
    """Keep the original ranking and recount after a prefix, before new box prices."""
    need, ban = constraints(parent, n)
    start = previous = int(parent["mass"])
    checkpoints = {1, len(trials), *(max(1, len(trials) * k // 10) for k in range(1, 10))}
    clauses = set()
    work = 0
    for i, t in enumerate(trials, 1):
        keys = [int(t["first_mask"], 16)]
        if t["second_mask"] != "-":
            keys.append(int(t["second_mask"], 16))
        work += int(t["work"])
        for j, label in enumerate(CELLS):
            if int(t["rejected"]) & (1 << j):
                clauses.add(frozenset(-m if s == "y" else m for m, s in zip(keys, label)))
        if i not in checkpoints:
            continue
        parts = list(survivors(n, need, ban, clauses))
        mass = sum(size for _, _, size in parts)
        check(mass <= previous, "nonmonotone prefix")
        previous = mass
        yield [case, seed, parent["id"], i, len(trials), work, len(clauses), len(parts), ratio(mass, start), mass]
    check(work == int(ledger["work"]) and start - previous == int(ledger["fresh_removed"]),
          "final prefix differs from trial count")


def main(prior, run, audits, dest):
    dest.mkdir(parents=True, exist_ok=True)
    stats, targets, stages, prices, leaders, profile, samples, splits = [], [], [], [], [], [], [], []
    matched = 0
    common = {r["case"]: r for r in records(dest / "box-summary.tsv")}
    for case in CASES:
        tag = name(case)
        folder = run / tag
        before = data(prior / tag / "propagation.json")
        result = data(folder / "disjoint.json")
        audit = data(audits / f"box-prices-{case}.json")
        n = data(folder / "RESULT.json")["leaves"]
        work = data(run / "metrics" / f"{tag}.json")["work"]
        visits = records(audits / f"{case}-boxes.tsv")
        boxes = records(folder / "boxes.tsv")
        variants = records(folder / "variants.tsv")
        tests = defaultdict(list)
        for t in records(folder / "trials.tsv"):
            tests[t["parent"]].append(t)
        matched += inherited_controls(case, prior / tag, folder, boxes)
        check(before["residual"] == result["initial"] and
              common[case]["residual"] == result["residual"] == audit["residual"] and
              audit["total"]["proofs"] == result["proofs"] == len(variants), f"mismatched audits {case}")
        check(all(before.get(k) == result.get(k) for k in ("score", "trees", "ceiling", "source_sha256")),
              "changed control or input")
        def total(k):
            return sum(int(r[k]) for r in visits)

        initial = int(result["initial"])
        mass = initial
        for stage, key in (("a9", None), ("inherited", "inherited_removed"), ("repriced", "rejected"),
                           ("trials", "fresh_removed"), ("final", "children_rejected")):
            loss = total(key) if key else 0
            mass -= loss
            check(mass >= 0, "negative stage count")
            stages.append([case, stage, loss, mass, ratio(mass, initial), ratio(loss, initial)])
        check(mass == int(result["residual"]) and total("inherited") == int(result["inherited"]),
              "wrong stage totals")
        live_seeds = sum(int(r["open"]) > 0 for r in visits)
        gain = (Decimal(initial) / mass).ln() / Decimal(2).ln()
        stats.append([case, result["ceiling"], result["roots"], live_seeds, total("boxes"),
                      result["boxes"], result["open"], result["tests"], result["proofs"],
                      result["common_required"], result["common_forbidden"], ratio(mass, initial),
                      before["max_cells"], result["max_cells"], work, f"{gain:.10f}",
                      f"{gain * 10**9 / work:.10f}", result.get("score", "-"), result.get("trees", "-")])

        for stage, r in {"all": audit["total"], **audit["stages"]}.items():
            if r["proofs"]:
                prices.append([case, stage, r["proofs"], r["work"], r["rejected"], r["ties"],
                               *(r[k][m] for k in ("winners", "mode_rejections") for m in MODES)])
        focus, replaced = set(), set()
        for v in visits:
            seed = v["seed"]
            if int(v["fresh_clauses"]) or int(v["final"]):
                replaced.add(v["parent"])
            if v["mode"] == "carry" and v["clauses"] == "0":
                continue
            focus.add(seed)
            fields = "mode parent questions tests work stopped clauses boxes fresh_clauses final open"
            targets.append([case, seed, *(v[k] for k in fields.split()),
                            ratio(v["inherited"], v["initial"]), ratio(v["residual"], v["inherited"]),
                            ratio(v["residual"], mass), v["max_cells"], v["residual"]])
            if int(v["tests"]):
                samples.extend(prefixes(case, n, seed, boxes[int(v["parent"]) - 1], tests[v["parent"]], v))
                for t in tests[v["parent"]]:
                    if v["mode"] == "split" or (t["second_mask"] == "-" and t["rejected"] == "5"):
                        for cell in ("yy", "ny"):
                            p = variants[int(t[cell + "_proof"]) - 1]
                            w = p["winner"]
                            splits.append([case, seed, v["parent"], t["test"], t["first_site"], t["first_states"],
                                           cell[0], p["proof"], MODES[int(w)], p["n" + w], p["d" + w],
                                           int(t["rejected"]) >> CELLS.index(cell) & 1])

        live = []
        for b in boxes:
            keep = b["rejected"] == "0" and b["id"] not in replaced
            if keep:
                live.append(b)
            if b["seed"] in focus:
                p = variants[int(b["proof"]) - 1]
                w = p["winner"]
                profile.append([case, b["seed"], b["id"], b["parent"], b["proof"], MODES[int(w)],
                                p["n" + w], p["d" + w], b["rejected"], int(keep), b["arity"], b["types"],
                                b["max_cells"], b["mass"]])
        check(len(live) == result["open"] and sum(int(b["mass"]) for b in live) == mass and
              max(int(b["max_cells"]) for b in live) == int(result["max_cells"]), "wrong terminal set")
        for by in ("mass", "max_cells"):
            for rank, b in enumerate(sorted(live, key=lambda x: -int(x[by]))[:5], 1):
                leaders.append([case, by, rank, b["seed"], b["id"], b["arity"], b["types"], b["max_cells"],
                                ratio(b["mass"], mass), ratio(mass - int(b["mass"]), mass)])
    check(matched == 27, "missing diagnostic boxes")
    table(dest / "campaign.tsv", "case ceiling a9_seeds live_seeds inherited_boxes boxes open tests proofs "
          "required forbidden retained prior_cells max_cells work log2_reduction bits_per_billion score trees", stats)
    table(dest / "targets.tsv", "case seed mode parent questions tests work stopped clauses boxes fresh_clauses "
          "children open inherited_over_initial retained_over_inherited share max_cells residual", targets)
    table(dest / "stages.tsv", "case stage removed mass retained removed_over_a9", stages)
    table(dest / "modes.tsv", "case stage proofs pricing_work rejected ties base pooled triangles combined "
          "base_rejected pooled_rejected triangles_rejected combined_rejected", prices)
    table(dest / "leaders.tsv", "case by rank seed box arity types max_cells share outside", leaders)
    table(dest / "profiles.tsv", "case seed box parent proof winner numerator denominator rejected live "
          "arity types max_cells mass", profile)
    table(dest / "prefixes.tsv", "case seed box prefix tests work clauses groups retained mass", samples)
    table(dest / "two-sided.tsv", "case seed box test site states answer proof winner numerator denominator rejected",
          splits)
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", costs(run))


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
