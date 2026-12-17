"""Structural safe screen for reused bundle prices. No alignment scoring in the gate."""

import argparse
import time
from collections import defaultdict
from functools import cache
from pathlib import Path

from bundles_probe import SEED, ft, native, rights
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def gate(subgraphs):
    """Count complete derivations by their set of missing input memberships."""
    require(1 <= len(subgraphs) <= 4, "expected one through four sublanguages")
    edges = sorted(set.union(*subgraphs), key=lambda e: e[1])
    slots = defaultdict(lambda: defaultdict(list))
    for e in edges:
        u, k, v = e
        absent = sum((e not in graph) << j for j, graph in enumerate(subgraphs))
        slots[u][k].append((v, absent))

    @cache
    def visit(u):
        acc = {0: 1}
        if isinstance(u, int):
            return acc
        require(bool(slots[u]), "unknown internal node")
        if u is not None:
            require(set(slots[u]) == set(u[1]), "incomplete physical partition")
        for group in slots[u].values():
            options = defaultdict(int)
            for v, extra in group:
                for m, n in visit(v).items():
                    options[m | extra] += n
            joint = defaultdict(int)
            for m, n in acc.items():
                for p, q in options.items():
                    joint[m | p] += n * q
            acc = joint
        return acc

    hist = visit(None)
    return (
        sum(hist.values()),
        sum(n for m, n in hist.items() if m & 3 == 3),
        hist.get(15, 0),
    )


def run(root, bridge, check):
    out = root / ("probe/bridge" if bridge else "probe")
    pin(out / "freeze.json")
    specs = {r["case"]: r for r in read_rows(root / "panel/roster.tsv")}
    prefixes = {r["case"]: r for r in read_rows(root / "panel/none.tsv")}
    rows = read_rows(out / "prices.tsv")
    result = []
    raw = time.process_time()
    two = four = 0.0
    for case, s in specs.items():
        tips = {
            v: 1 << i
            for i, v in enumerate(sorted(ft.data(f"literal-{SEED}/{case}")["leaves"]))
        }
        founder = rights(native(Path(s["snapshot"]) / "source.pb"), tips)
        paid = rights(native(Path(prefixes[case]["snapshot"]) / "source.pb"), tips)
        require(founder <= paid, "lost founder")
        files = {}
        for r in rows:
            if r["case"] != case:
                continue
            for j in ("1", "2"):
                path = Path(r["file" + j])
                key = r["sha" + j]
                if key not in files:
                    require(digest(path) == key, "changed donor")
                    files[key] = rights(native(path), tips)
            a, b = files[r["sha1"]], files[r["sha2"]]
            t = time.process_time()
            old = founder | a | b
            count, mix, _ = gate([paid, old])
            two += time.process_time() - t
            t = time.process_time()
            total, mixed, triple = gate([paid, old, paid | a, paid | b])
            four += time.process_time() - t
            require(
                count == total == int(r["both_paths"])
                and mixed == mix == int(r["mixed"])
                and triple == int(r["triple"]),
                "support mismatch",
            )
            baseline = min(int(r["cached"]), int(r["job2"]))
            singles = min(baseline, int(r["left"]), int(r["right"]))
            require(
                (mix or baseline == int(r["both"]))
                and (triple or singles == int(r["both"])),
                "screen error",
            )
            result.append(
                {
                    "case": case,
                    "parent": r["parent"],
                    "cache_safe": int(not mix),
                    "after_singles_safe": int(not triple),
                    "mixed": mixed,
                    "triple": triple,
                    "novel": r["novel"],
                }
            )
    path = out / "gate.tsv"
    table(path, result, check=check or path.exists())
    require(
        read(out / "freeze.json")[str(out / "prices.tsv")]
        == digest(out / "prices.tsv"),
        "drift",
    )
    print(len(result), two, four, time.process_time() - raw, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--bridge", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.bridge, args.check)
