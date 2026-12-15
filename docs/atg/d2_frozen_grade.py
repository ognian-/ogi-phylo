"""Only this grader opens pre-existing exact four-mark prices."""

import argparse
import json
from pathlib import Path

from d1_contacts import DIGESTS, digest, dump
from d1_pivots import read
from d2_frozen_rank import proper


def expected(order, hits, b):
    b = min(b, len(order))
    cutoff = sorted(order)[b - 1]
    hard = sum(x < cutoff for x in order)
    fraction = (b - hard) / order.count(cutoff)
    return sum(
        int(x < cutoff) + fraction * (x == cutoff)
        for x, t in zip(order, hits, strict=True)
        if t
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path)
    parser.add_argument("truth", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    folder = args.out
    path = folder / "sealed.json"
    obj = json.loads(path.read_text())
    assert tuple(obj["inputs"]) == DIGESTS
    for name, pin in obj["sources"].items():
        check = args.base / "pilot" / name if name == "sealed.json" else folder / name
        assert digest(check) == pin
    truth = args.truth / "frontier-4.json"
    assert (
        digest(truth)
        == "16c0e9e61ac44af9d096fb51c5ab276c939fc39abcd672f8d55c5b4c8c168d93"
    )
    exact = read(truth, 4)
    for k in (2, 3):
        prev = read(args.base / f"frontier-{k}.json", k)
        assert prev == {s: v for s, v in exact.items() if len(s) <= k}
    best = {s: exact[()] - v for s, v in exact.items() if s}
    assert all(proper(best, s) < v for s, v in best.items())
    flat = {s for s in best if proper(best, s) == 0}
    optimal = {s for s in best if best[s] == max(best.values())}
    print("strict", len(best), "flat", len(flat), "optimal", len(optimal))
    systems = {}
    for mode, data in obj["menus"].items():
        prices = {tuple(s): g for s, g, *_ in data["supports"]}
        predicted = {tuple(s) for s, _, flag, *_ in data["supports"] if flag}
        totals = {}
        for k in (1, 2, 3, 4):
            support = {s for s in prices if len(s) == k}
            good = {s for s in support if best.get(s) == prices[s]}
            counts = [
                len(support),
                len(good),
                len(support & predicted),
                len(support & predicted & flat),
                len(good & optimal),
            ]
            totals[k] = counts
            print(mode, k, counts)
        systems[mode] = totals
        if mode == "relocate":
            assert all(best[s] == v for s, v in prices.items())
            assert predicted == flat and optimal <= prices.keys()
            missed = sorted(best.keys() - prices.keys())
    ranks = {}
    for k, rec in obj["ranks"].items():
        order = rec["orders"]
        trial = [tuple(s) for s in rec["trial"]]
        assert len(trial) == len(set(trial))
        hits = [s in flat for s in trial]
        assert sum(hits) == sum(len(s) == int(k) for s in flat)
        print(k, "population", len(trial), "flat", sum(hits))
        scores = {}
        for label, values in order.items():
            scores[label] = [expected(values, hits, b) for b in obj["quota"]]
            print(label, *(round(x, 3) for x in scores[label]))
        ranks[k] = scores
    dump(
        folder / "grade.json",
        {
            "seal": digest(path),
            "truth": digest(truth),
            "systems": systems,
            "missing": [(s, best[s]) for s in missed],
            "quota": obj["quota"],
            "rankings": ranks,
        },
    )


if __name__ == "__main__":
    main()
