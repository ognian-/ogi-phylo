"""Count exact named trees added by two-winner admissions and audit their costs."""

import argparse
from pathlib import Path

from alternatives_rights import digest
from alternatives_rights_dual import ORDERS, grammar, native, ordered
from alternatives_rights_race import (
    choose,
    read_rows,
    require,
    setup,
    table,
    verify_pins,
)
from preserve_rights_cost import summary
from reach_policy_language import language


def support(paths):
    graphs = [grammar(native(p / "source.pb")) for p in paths]
    counts, _ = language(graphs)

    # Controls include the same opening, the incumbent-derived donor and the
    # best alternative. The two dual grammars must agree as named languages.
    def count(*wanted, exclude=()):
        return sum(
            n
            for ids, n in counts.items()
            if all(i in ids for i in wanted) and all(i not in ids for i in exclude)
        )

    require(count(3) == count(4) == count(3, 4), "dual order changed language")
    winners = [p / "witness.pb" for p in paths]
    return {
        "opening": count(0),
        "incumbent": count(1),
        "alternative": count(2),
        "both": count(3),
        "added": count(3, exclude=(2,)),
        "new_over_union": count(3, exclude=(1, 2)),
        "alternative_absent": count(2, exclude=(3,)),
        "incumbent_absent": count(1, exclude=(3,)),
        "paths_added": graphs[3].paths - graphs[2].paths,
        "identical_grammar": int(
            digest(paths[3] / "source.pb") == digest(paths[4] / "source.pb")
        ),
        "same_order": int(ordered(winners[2]) == ordered(winners[3])),
        "same_literal": int(digest(winners[2]) == digest(winners[3])),
    }


def run(archive, check):
    root = archive / "rights/dual"
    verify_pins(root / "audit.json")
    _, broad, stages, candidates = setup(archive)
    merged = {
        (r["case"], r["method"], int(r["stage"])): r
        for r in read_rows(root / "native.tsv")
    }
    out = []
    work = []
    for c, q in candidates.items():
        if not choose(q):
            continue
        for n in (0, 2, 4, 8):
            idx = max(2, n)
            singles = [stages[idx][c, q[m]["branch"]] for m in ("incumbent", "all4")]
            duals = [merged[c, m, idx] for m in ORDERS]
            paths = [Path(broad[c]["snapshot"])]
            for j, r in enumerate([*singles, *duals]):
                paths.append(
                    Path(r["snapshot"])
                    if n
                    else Path(r["folder"]) / "run" / f"grammar-{1 + int(j >= 2):06d}"
                )
            result = support(paths)
            out.append({"case": c, "horizon": n, **result})
            if n:
                base = summary(singles[1])
                for method, r in zip(ORDERS, duals, strict=True):
                    diff = {
                        k: v - base[k]
                        for k, v in summary(r).items()
                        if k.endswith("_work")
                    }
                    work.append({"case": c, "horizon": n, "method": method, **diff})
    for name, rows in [("support", out), ("work", work)]:
        path = root / f"{name}.tsv"
        table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
