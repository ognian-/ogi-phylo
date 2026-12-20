"""Find binary site decisions common to every surviving conditional family.

python3 -B tests/topology_family/implications.py R21_ARCHIVE A6_RUN A7_RUN OUT_DIR
Use after checking each plan and partition. A variable label describes
the surviving language. It does not assert two different optimal trees.
"""

import sys
from collections import Counter
from itertools import combinations
from pathlib import Path

from a6_report import CASES, name, records
from campaign import check, data, table
from independent import dataset
from intersections import residual
from lookahead import candidates
from pairs import crosses
from profiles import masks
from projections import load, surviving_leaves
from signals import measurements


def family(n, row):
    return (masks(row["required"], n) | {(1 << n) - 1},
            masks(row["forbidden"], n), int(row["mass"]))


def decide(n, rows, bit):
    """Stop as soon as both complementary branches have positive mass."""
    yes = no = False
    for need, ban, mass in rows:
        if bit in need:
            yes = True
        elif bit in ban or any(crosses(bit, x) for x in need):
            no = True
        else:
            amount = residual(n, need | {bit}, ban)
            check(0 <= amount <= mass, "invalid support")
            yes |= amount > 0
            no |= amount < mass
        if yes and no:
            return "variable"
    check(yes or no, "cannot infer from an empty family")
    return "required" if yes else "forbidden"


def junctions(folder, panel, live, groups, sizes, alternatives):
    """Assess the binary split menu and look for missing clades on d6.

    A union of derived states is just a clade question. Neither answer
    implies that the original multistate character is perfect.
    """
    unresolved = candidates(folder, panel)
    maximum = max(int(r["max_cells"]) for r in live)
    for r, group in zip(live, groups, strict=True):
        eligible = sum(decide(panel.n, [group], m) == "variable" for m in unresolved.values())
        sizes.append([folder.name, r["leaf"], r["node"], r["max_cells"], eligible])
        if folder.name != "plan-d6" or int(r["max_cells"]) != maximum or eligible:
            continue
        need, ban, mass = group
        seen = set(panel.binary.values())
        for site in panel.sites:
            col = panel.columns[site - 1]
            states = sorted(set(col) - {col[0]})
            if len(states) < 2:
                continue
            for size in range(1, len(states) + 1):
                for subset in combinations(states, size):
                    mask = sum(1 << i for i, state in enumerate(col[1:]) if state in subset)
                    if mask in seen or not 1 < mask.bit_count() < panel.n:
                        continue
                    seen.add(mask)
                    if decide(panel.n, [group], mask) != "variable":
                        continue
                    a = residual(panel.n, need | {mask}, ban)
                    b = residual(panel.n, need, ban | {mask})
                    check(a > 0 and b > 0 and a + b == mass, "multistate split lost refinements")
                    yes = panel.profile(need | {mask}, ban).max_cells
                    no = panel.profile(need, ban | {mask}).max_cells
                    alternatives.append([r["node"], site, hex(mask), mask.bit_count(), maximum, yes, no,
                                         a, b])


def audit(archive, prior, root, case, sites, witnesses, sizes, alternatives):
    tag = case.removeprefix("control-")
    old, folder = prior / name(tag), root / (case if case != tag else name(tag))
    plan, panel = load(archive, old, folder, tag)
    source = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / source / "cold" / tag / "solution/witness.pb"
    names, columns, _, _, _ = dataset(witness, folder)
    ranks = {k.encode(): i for i, k in enumerate(names)}
    pins = (plan["reference_sha256"], plan["observations_sha256"])
    score, _, present, _ = measurements(witness, ranks, pins, columns)
    n = panel.n
    report = data(folder / "adaptive.json")
    nodes = records(folder / "adaptive.tsv")
    raw = [list(surviving_leaves(d, data(d / "frontier.json")).values()) for d in (old, folder)]
    raw.append([r for r in nodes if r["branch"] == "root" and r["status"] != "rejected"])
    raw.append([r for r in nodes if r["status"] == "open"])
    groups = [[family(n, r) for r in batch] for batch in raw]
    if tag in ("d2", "d6"):
        junctions(folder, panel, raw[-1], groups[-1], sizes, alternatives)
    check(sum(v[2] for v in groups[-1]) == int(report["residual"]), "incorrect open mass")
    matches = [r for r, (need, ban, _) in zip(raw[-1], groups[-1])
               if need <= present and not ban & present]
    check(len(matches) <= 1 and (len(matches) == 1 or report["conditional"]), f"{case} witness lost")
    if matches:
        r, = matches
        witnesses.append((case, score, report["ceiling"], r["leaf"], r["node"], r["arity"],
                          r["types"], r["max_cells"], r["mass"]))
    else:
        witnesses.append((case, score, report["ceiling"], *["-"]*6))
    counts = Counter()
    for site, bit in sorted(candidates(folder, panel).items()):
        labels = [decide(n, group, bit) for group in groups]
        check(all(a == "variable" or a == b for a, b in zip(labels[1:], labels[2:])),
              "a descendant lost a proven decision")
        if not report["conditional"] and labels[-1] != "variable":
            check((bit in present) == (labels[-1] == "required"), "contradicted witness")
        sites.append((case, site, *labels, int(bit in present)))
        counts[labels[0], labels[-1]] += 1
    print(case, dict(counts), "witness", witnesses[-1][3:8], flush=True)


def main(archive, prior, root, output):
    output.mkdir(exist_ok=True)
    sites, witnesses, sizes, alternatives = [], [], [], []
    for case in (*CASES, "control-d10"):
        audit(archive, prior, root, case, sites, witnesses, sizes, alternatives)
    table(output / "implications.tsv", "case site a6 pairs bounds adaptive witness_present", sites)
    table(output / "witnesses.tsv", "case score ceiling leaf node arity types max_cells refinements", witnesses)
    table(output / "remaining.tsv", "plan leaf node max_cells eligible_binary", sizes)
    table(output / "d6-alternatives.tsv", "node site mask tips max_cells required_cells forbidden_cells "
          "required_mass forbidden_mass", alternatives)


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
