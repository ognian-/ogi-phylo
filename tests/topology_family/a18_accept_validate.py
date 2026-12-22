"""Fresh native checks of selected menus without access to unpurchased offers."""
from pathlib import Path
import sys
import json

from a18_accept_lock import PANELS, baseline, check, count, read, write
from a18_accept_full import reprice


def main():
    root, d = (Path(s).resolve() for s in sys.argv[1:])
    source = root / "larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
    results = []
    work = d / "partial"
    work.mkdir()
    for tag in (*PANELS[1:], "J"):
        base, grammar = baseline(root, d, tag)
        raw = base / grammar
        proposals = (d / f"{tag}.splits.tsv").read_text().splitlines(keepends=True)
        actions = read(d / f"{tag}.selected.tsv")
        steps = read(d / f"{tag}.steps.tsv")
        overlap = read(d / f"{tag}.overlaps.tsv")

        def menu(policy, k):
            return {int(a["offer"]) for a in actions if a["policy"] == policy and int(a["k"]) <= k}

        cache = {}

        def test(policy, k, bought, expected):
            key = tuple(sorted(bought))
            if key not in cache:
                name = f"{tag}-{policy}-{k}"
                offer = work / f"{name}.splits.tsv"
                with offer.open("w") as f:
                    f.write(proposals[0])
                    for j in key:
                        f.writelines(proposals[1 + 2*j:3 + 2*j])
                out = reprice(d / "tool", source, work, name, (raw, offer))
                cache[key] = name, count(out)
            name, actual = cache[key]
            check(actual == expected, "native restricted reprice disagrees")
            meter = json.loads((work / f"{name}-produce.json").read_text())
            results.append((tag, policy, k, len(key), name, actual, meter["work"], meter["peak_bytes"]))

        for row in steps:
            policy, k = row["policy"], int(row["k"])
            if tag == "J" and (policy != "joint" or k != 16):
                continue
            if tag not in ("N1", "J") and (policy != "updated" or k not in (256, 1024)):
                continue
            selected = menu(policy, k)
            check(len(selected) == k, "bad purchase count")
            test(policy, k, selected, row["named"])
        if tag == "N1":
            for row in overlap:
                if row["policy"] != "joint":
                    continue
                k = int(row["k"])
                left, right = menu("joint", k), menu("direct", k)
                test("both", k, left & right, row["common"])
                test("either", k, left | right, row["repriced"])
    write(d / "d10-accept-native.tsv", "panel policy k offers receipt named work peak_bytes", results)


if __name__ == "__main__":
    main()
