"""Reconstruct every tiny binary site graph and check each modular minimum."""

import argparse
import csv
import json
from itertools import combinations
from pathlib import Path

import flow_modular as grid
import flow_panel
import geo_panel
import numpy as np
from directed_geometry import check


def graph(x, n):
    taxa = [x["reference"], *x["leaves"].values()]
    sets = []
    cols = []
    for j, col in enumerate(zip(*taxa, strict=True), start=1):
        split = frozenset(i for i, v in enumerate(col) if v != col[0])
        if len(set(col)) == 2 and split not in sets:
            cols.append(j)
            sets.append(split)
        if len(cols) == n:
            break
    edges = [
        (i, j)
        for i, j in combinations(range(n), 2)
        if sets[i] & sets[j] and sets[i] - sets[j] and sets[j] - sets[i]
    ]
    return cols, edges


def independent(n, edges, q):
    # Enumerate site residues. The paid excess is computed using the
    # aggregate rounding correction per completed constraint.
    a = np.arange(q**n, dtype=np.int32)
    rows = [(a // q**j) % q for j in range(n)]
    d = [sum(j in e for e in edges) for j in range(n)]
    D = max(1, max(d))
    correction = sum((rows[i] + rows[j] - 1) // q for i, j in edges)
    price = D * sum(rows) - len(edges) - q * correction
    optimum = int(price.min())
    return optimum, (optimum + len(edges) + D - 1) // D


def check_rows(archive, directory):
    manifest = json.loads((directory / "manifest.json").read_bytes())
    geo_panel.require_pins(directory, manifest["files"])
    source = geo_panel.sha((archive / "panel/prefix.jsonl").read_bytes())
    check(source == manifest["prefix"], "wrong prefix")
    with (directory / "screen.tsv").open() as f:
        rows = {
            (r["uid"], int(r["n"]), int(r["q"])): r
            for r in csv.DictReader(f, delimiter="\t")
        }
    controls = []
    for record in flow_panel.records(archive):
        uid = record["uid"]
        for n in (5, 6, 7):
            ids, edges = graph(record["data"], n)
            max_independent = max(
                len(t)
                for size in range(n + 1)
                for t in combinations(range(n), size)
                if all(i not in t or j not in t for i, j in edges)
            )
            for q in (2, 4):
                s = rows.pop((uid, n, q))
                check(
                    ids == list(map(int, s["sites"].split(",")))
                    and ",".join(str(i) + str(j) for i, j in edges) == s["edges"],
                    "site mismatch",
                )
                check(
                    independent(n, edges, q) == (int(s["cost"]), int(s["rounded"])),
                    "cost",
                )
                check(int(s["cover"]) == n - max_independent, "cover")
            if n == 7:
                rounds = {}
                fees = {}
                for q in (2, 3, 4, 5):
                    fees[q], rounds[q] = independent(n, edges, q)
                    if q in (3, 5):
                        check(
                            grid.trellis(edges, range(n), q)[0] == fees[q], "odd prime"
                        )
                signature = sorted(sum(i in e for e in edges) for i in range(n))
                controls.append(
                    {
                        "uid": uid,
                        "role": record["role"],
                        "degrees": "".join(map(str, signature)),
                        "m": len(edges),
                        "cover": n - max_independent,
                        **{f"q{q}": rounds[q] for q in rounds},
                        **{f"fee{q}": fees[q] for q in fees},
                    }
                )
    check(not rows, "unmatched case")
    return controls


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    controls = check_rows(args.archive, args.directory)
    for q in (2, 4):
        groups = {}
        held = []
        for r in controls:
            key = r["degrees"]
            value = r[f"fee{q}"] / max(1, int(key[-1]))
            if r["role"] == "train":
                groups.setdefault(key, []).append(value)
            else:
                held.append((key, value))
        mean = np.mean([v for values in groups.values() for v in values])
        errors = [abs(v - np.mean(groups.get(k, [mean]))) for k, v in held]
        print(
            "degree lookup q",
            q,
            "seen in training",
            sum(k in groups for k, _ in held),
            "MAE",
            np.mean(errors),
        )
    geo_panel.publish(
        args.directory, {"prime_check.tsv": geo_panel.tsv(controls)}, args.verify
    )
    for role in ("train", "test"):
        data = [r for r in controls if r["role"] == role]
        print(
            role,
            len(data),
            "q4>q2",
            sum(r["q4"] > r["q2"] for r in data),
            "q4>max(2,3,5)",
            sum(r["q4"] > max(r["q2"], r["q3"], r["q5"]) for r in data),
        )


if __name__ == "__main__":
    main()
