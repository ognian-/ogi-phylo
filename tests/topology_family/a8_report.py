"""Compare one-step split policies on identical A8 inputs after receipt audits.

python3 -B tests/topology_family/a8_report.py R21_ARCHIVE A7_RUN A8_RUN AUDIT_DIR REPORT_DIR
"""

from collections import Counter, defaultdict
from pathlib import Path
import sys

from a6_report import CASES, costs, name, ratio, records
from campaign import check, data, table
from extension_witnesses import intersection as witness_count, witness
from implications import decide, family
from lineage import count
from pairs import crosses, residual
from profiles import masks
from questions import families


def rank(row, priced=False, balance=True):
    key = []
    for field in ("cells", "mass") if balance else ("cells",):
        values = [0 if priced and row[side + "_rejected"] == "1" else int(row[side + "_" + field])
                  for side in ("yes", "no")]
        key.extend(sorted(values, reverse=True))
    return (*key, int(row["site"]), int(row["states"]))


def policies(rows):
    binary = [q for q in rows if q["binary"] == "1"]
    for label, options, priced, balance in (
        ("binary_chart", binary, False, False), ("chart", rows, False, True),
        ("binary_priced", binary, True, True), ("priced", rows, True, True)
    ):
        q = min(options, key=lambda x: rank(x, priced, balance), default=None)
        if q and label in ("chart", "priced"):
            check(q[label] == "1", f"wrong {label} choice")
        yield label, q


def joint(panel, root, questions, intersection):
    # All question bounds share this parent. Requiring the complements
    # of excluded branches intersects them without summing overlaps.
    need = masks(root["required"], panel.n) | {panel.full}
    ban = masks(root["forbidden"], panel.n)
    need |= {int(q["mask"], 16) for q in questions if q["no_rejected"] == "1"}
    ban |= {int(q["mask"], 16) for q in questions if q["yes_rejected"] == "1"}
    mass = count(panel.n, need, ban)
    extent = panel.profile(need, ban).max_cells if mass else 0
    if mass:
        intersection.append((need, ban, mass))
    return mass, extent


def compare(case, archive, prior, folder, ext, stages, detail, common, leaders):
    _, panel, sources, menu, _ = families(archive, prior, case, False)
    intersection = []
    by_seed = defaultdict(list)
    for row in records(folder / "questions.tsv"):
        by_seed[int(row["seed"])].append(row)
    summary = defaultdict(Counter)
    focus = set(map(int, ext["focus"].split(",")))

    def record(label, seed, mass, cells, q=None):
        state = summary[label]
        state["roots"] += 1
        if q:
            state["questions"] += 1
            state["multistate"] += q["binary"] == "0"
            a, b, x, y = rank(q, priced=True)[:4]
            mass, cells = x + y, a
            state["open"] += bool(a) + bool(b)
            state["absence_closed"] += q["no_rejected"] == "1"
        else:
            state["open"] += bool(mass)
        state["closed"] += not mass
        state["mass"] += mass
        if cells > state["cells"]:
            state["cells"], state["largest"] = cells, seed
        if mass > state["peak"]:
            state["peak"], state["heaviest"] = mass, seed
        return mass, cells

    entries = records(folder / "families.tsv")
    for r in entries:
        if r["parent"] != "0":
            continue
        seed = int(r["seed"])
        source = sources[seed]
        before, box = int(source["mass"]), int(source["max_cells"])
        record("a7", seed, before, box)
        mass, cells = (0, 0) if r["rejected"] == "1" else (before, box)
        record("repriced", seed, mass, cells)
        rows = by_seed[seed] if mass else []
        results = [record(label, seed, mass, cells, q) for label, q in policies(rows)]
        combined = joint(panel, source, rows, intersection) if rows else (mass, cells)
        if mass and not rows:
            intersection.append(family(panel.n, source))
        record("joint", seed, *combined)
        check(0 <= combined[0] <= min(x for x, _ in results) <= mass, "invalid intersection")
        if seed in focus:
            detail.append([case, seed, r["status"], before, box,
                           *(v for pair in results for v in pair), *combined])
    actual = summary["priced"]
    check((actual["mass"], actual["open"], actual["cells"], actual["questions"]) ==
          (int(ext["residual"]), ext["open"], int(ext["max_cells"]), ext["splits"]),
          f"{case} native selection mismatch")
    for mode, stats in summary.items():
        check(stats["roots"] == len(sources), "missing seed")
        stages.append([case, mode, *(stats[k] for k in ("roots", "questions", "multistate",
                      "absence_closed", "closed", "open", "largest", "cells", "heaviest")),
                      ratio(stats["peak"], stats["mass"]), ratio(stats["mass"], summary["a7"]["mass"]),
                      stats["mass"]])
    groups = [[family(panel.n, row) for row in sources.values()],
              [family(panel.n, row) for row in entries if row["parent"] == "0" and row["rejected"] == "0"],
              [family(panel.n, row) for row in entries if row["status"] == "open"], intersection]
    live = [r for r in entries if r["status"] == "open"]
    for metric in ("mass", "max_cells"):
        for i, row in enumerate(sorted(live, key=lambda x: -int(x[metric]))[:5], 1):
            leaders.append([case, metric, i, *(row[k] for k in ("seed", "node", "branch", "arity",
                            "types", "max_cells")), ratio(row["mass"], ext["residual"]),
                            ratio(int(ext["residual"]) - int(row["mass"]), ext["residual"])])
    if not ext["conditional"]:
        _, _, key, _, total, _ = witness(archive, prior / name(case), case)
        check(sum(witness_count(panel.n, key, a, b) for a, b, _ in intersection) == total,
              "combining deductions lost a witness resolution")
    recounted = False
    for q in menu:
        labels = [decide(panel.n, stage, q.mask) for stage in groups]
        check(all(a == "variable" or a == b for a, b in zip(labels, labels[1:])),
              "lost a common decision")
        if labels[0] != labels[-1]:
            # Independently impose the opposite decision everywhere and
            # count by recursion on the largest forbidden clade.
            if not recounted:
                check(all(residual(panel.n, a, b) == m for a, b, m in intersection), "mass differs")
                recounted = True
            for need, ban, _ in intersection:
                if labels[-1] == "required":
                    check(q.mask in need or not residual(panel.n, need, ban | {q.mask}), "optional clade")
                elif q.mask not in ban and not any(crosses(q.mask, x) for x in need):
                    check(not residual(panel.n, need | {q.mask}, ban), "possible clade")
        common.append([case, q.site, q.states, int(q.binary), q.mask.bit_count(), *labels, hex(q.mask)])


def main(archive, prior, run, audits, dest):
    dest.mkdir(parents=True, exist_ok=True)
    stats, bounds, stages, detail, common, leaders = [], [], [], [], [], []
    for case in CASES:
        folder = run / name(case)
        ext = data(folder / "extension.json")
        audit = data(audits / f"wide-{case}.json")
        check(ext["proofs"] == audit["proofs"] and ext["residual"] == audit["residual"], case)
        old = data(prior / name(case) / "adaptive.json")
        q = records(folder / "questions.tsv")
        for mode, record in audit["root_bounds"].items():
            bounds.append([case, mode, audit["roots"], *(record[k] for k in (
                "stronger", "equal", "weaker", "rejected", "new", "lost", "rejected_mass"))])
        if ext["partitioned"]:
            check((old["score"], old["trees"]) == (ext["score"], ext["trees"]), case)
        else:
            compare(case, archive, prior, folder, ext, stages, detail, common, leaders)
        stats.append([case, ext["ceiling"], old["open"], ext["roots"], audit["roots_rejected"],
                      ext["candidates"], sum(r["binary"] == "0" for r in q), ext["proofs"],
                      audit["wide_grid_terms"], ext["splits"], audit["chosen_rejected"], ext["open"],
                      old["max_cells"], ext["max_cells"], ratio(ext["residual"], old["residual"]),
                      ext.get("score", "-"), ext.get("trees", "-")])
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", costs(run))
    table(dest / "campaign.tsv", "case ceiling a7_open roots root_rejected questions multistate proofs "
          "grid_terms splits rejected_children open a7_max_cells max_cells retained score trees", stats)
    table(dest / "bounds.tsv", "case pricing roots stronger equal weaker rejected new lost rejected_mass", bounds)
    table(dest / "policies.tsv", "case policy roots splits multistate absence_closed closed_roots open "
          "widest max_cells heaviest heaviest_share retained mass", stages)
    table(dest / "focus.tsv", "case seed status a7_mass a7_cells binary_chart_mass binary_chart_cells "
          "chart_mass chart_cells binary_priced_mass binary_priced_cells priced_mass priced_cells "
          "joint_mass joint_cells", detail)
    table(dest / "support.tsv", "case site states binary tips a7 repriced priced joint mask", common)
    table(dest / "leaders.tsv", "case by rank seed node branch arity types max_cells share outside", leaders)


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
