"""Cross-check the incumbent site conditions and late candidate coverage."""

import argparse
import hashlib
import json
from pathlib import Path


def check(root):
    folder = root / "branch"
    raw = (root / "signal/site629.txt").read_bytes()
    if (
        hashlib.sha256(raw).hexdigest()
        != "402ade4d15f1a54f4c9c6cd8e7f2f15fc9f6769597f6517fc062bea855a6ed01"
    ):
        raise ValueError("owner")
    x = list(map(int, raw.split()))
    if len(x) != 667 or 375 + sum(x) != 629:
        raise ValueError("629 site excess")
    output = {}
    for name in ("initial.point", "alt.point", "last.points"):
        rows = [
            list(map(int, r.split()))[:667]
            for r in (folder / name).read_text().splitlines()[1:]
        ]
        if not all(375 + sum(y) == 628 for y in rows):
            raise ValueError(name)
        output[name] = {
            "increase": [i + 1 for i, c in enumerate(x) if all(y[i] > c for y in rows)],
            "decrease": [i + 1 for i, c in enumerate(x) if all(y[i] < c for y in rows)],
        }
        if name == "last.points":
            for branch in ("dual/beam-6.json", "triples/other.json"):
                pool = json.loads((root / branch).read_bytes())
                n = sum(
                    any(
                        sum(y[i] for s in supports for i in s) < sum(prices) + r
                        for supports, prices, r in pool
                    )
                    for y in rows
                )
                output[branch] = [len(pool), n]
    print(
        output["last.points"], output["dual/beam-6.json"], output["triples/other.json"]
    )
    (folder / "owner.json").write_text(json.dumps(output, indent=2))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    check(cli.parse_args().root)
