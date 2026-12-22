"""Replay the three minimal de novo pairs on the unaugmented native grammar."""

from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path

from a14_exchange import run
from a15_exchange import audit
from a15_founder import Experiment, check, proper, table
from a15_founder_expand import extract, price
from a15_founder_native import read
from a16_accept_donors import observed
from strassen_founders import productions


def main(binary, source, panel, observed_rows, out):
    out.mkdir()
    e = Experiment(source)
    files = [Path(s) for s in (panel / "fresh-de-novo.list").read_text().splitlines()]
    material = [observed(e, p) for p in files]
    rows = read(observed_rows / "de-novo.tsv")
    base = {r["lineages"]: r for r in rows if r["grammar"] == "base"}
    check(len(base) == 63 and all(base[r["lineages"]]["best"] == r["best"] for r in rows),
          "de novo NNI prices differ")
    wins = [set(map(int, key.split(","))) for key, r in base.items() if r["best"] == "629"]
    pairs = [k for k in wins if not any(j < k for j in wins)]
    check(len(wins) == 28 and len(pairs) == 3 and all(len(k) == 2 for k in pairs), "minimality changed")
    result = []
    for group in pairs:
        ids = sorted(group)
        candidates = [i - 32101 for i in ids]
        label = ",".join(map(str, ids))
        roots = [material[i] for i in candidates]
        expected = base[label]
        shapes = productions([proper(t) for t in roots], e.n)
        rules = {m: {tuple(sorted(pair)) for pair in options} for m, options in shapes.items()}
        best, states = price(e, rules, Counter(), 100000)
        live, _ = extract(states)
        trees = {}
        for r in live:
            if r.splits:
                a, b = r.splits[0]
                trees[r] = e.join(trees[a], trees[b])
            else:
                trees[r] = e.tips[r.mask]
        target = trees[states[0]]
        check(best == e.score(target) == 629 and sum(v.count for v in states) == int(expected["count"]),
              "wrong target")
        e.verify({629: [proper(target)]})
        e.export(target, out / f"{label}.pb")
        path = out / label
        meters = [run(binary, [files[i] for i in candidates], path, verify=v, locality=False,
                      extra=["--compact", "--directed"]) for v in (False, True)]
        native = json.loads((path / "RESULT.json").read_bytes())
        check(native["score"] == best and native["optimal_trees"] == expected["count"], "native pair differs")
        original = out / (label + "-full")
        run(binary, [files[i] for i in candidates], original, locality=False)
        audit(path, original, [proper(t) for t in roots], e.n, e.columns)
        result.append([*ids, *(e.score(t) for t in roots), best, expected["count"], native["trees"],
                       native["states"], native["rules"], *(m["work"] for m in meters), target.key.hex()])
    table(out / "pairs.tsv", "first second price_a price_b best optimal total states rules work verify_work "
          "witness", result)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("binary", "source", "panel", "observed_rows", "out"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.binary, args.source, args.panel, args.observed_rows, args.out)
