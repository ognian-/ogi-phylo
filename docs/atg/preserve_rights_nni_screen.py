"""Transfer ranked structural exchange positions from one tree to a common scaffold."""

import argparse
import json
from math import comb
from pathlib import Path

from preserve_rights_nni import (
    SEED,
    Landscape,
    ft,
    layout,
    neighbors,
    read_rows,
    require,
    rotate,
    seal,
    table,
    template,
    verify_pins,
)


def random_minimum(values, k):
    """Expected best score after k positions sampled uniformly without replacement."""
    n = len(values)
    require(1 <= k <= n, "invalid sample")
    return sum(
        v * comb(n - i - 1, k - 1) for i, v in enumerate(sorted(values)[: n - k + 1])
    ) / comb(n, k)


def run(archive, check):
    root = archive / "rights"
    base = root / "nni"
    verify_pins(base / "lock.json")
    rows = [r for r in read_rows(root / "roster.tsv") if r["arm"] == "broad"]
    codes = read_rows(base / "exchanges.tsv")
    records = []
    for r in rows:
        c = r["case"]
        x = rotate(ft.data(f"literal-{SEED}/{c}"), int(r["target"]), int(r["anchor"]))
        g = Landscape(x)
        s = template(json.loads(r["scaffold"]))
        visits = {}
        price = int(r["admission"])
        for v in codes:
            if v["case"] != c:
                continue
            t = layout(s, ft.tree(x, 0, int(v["code"])))
            prices = [g.score(u) for u in neighbors(t)]
            require(
                len(prices) == 52
                and min([int(v["source"]), *prices]) == int(v["best"]),
                "inventory mismatch",
            )
            if int(v["incumbent"]):
                incumbent = prices
            else:
                visits[int(v["code"])] = int(v["source"]) - price, prices
        initial = min([price, *incumbent])
        order = sorted(range(52), key=lambda j: (incumbent[j], j))
        for slack in [1, 2, 4, 8, 100000]:
            alternatives = [values for gap, values in visits.values() if gap <= slack]
            profile = [
                min([initial, *[values[j] for values in alternatives]])
                for j in range(52)
            ]
            for k in [1, 2, 4, 8, 16, 32, 52]:
                score = min(profile[j] for j in order[:k])
                records.append(
                    {
                        "case": c,
                        "slack": slack,
                        "k": k,
                        "exchanges": 52 + k * len(alternatives),
                        "score": score,
                        "incumbent": initial,
                        "savings": initial - score,
                        "random_savings": round(
                            initial - random_minimum(profile, k), 8
                        ),
                    }
                )
    path = base / "screen.tsv"
    table(path, records, check=check or path.exists())
    seal(
        base / "screen.json",
        [Path(__file__).resolve(), base / "lock.json", path],
        check,
    )
    for slack in [1, 2, 4, 8, 100000]:
        for k in [1, 2, 4, 8, 16, 32, 52]:
            group = [r for r in records if r["slack"] == slack and r["k"] == k]
            print(
                slack,
                k,
                sum(r["exchanges"] for r in group),
                sum(r["savings"] for r in group),
                round(sum(r["random_savings"] for r in group), 2),
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
