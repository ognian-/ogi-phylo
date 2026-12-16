"""Encode distinct ordered four-job trees from frozen prefix panels."""

import argparse
import json
from pathlib import Path
from time import process_time

import numpy as np

import frontier_trials as ft
import geo_panel as ep
import phase_temporal as phase
import response_intervene_bits as packed
import survive_predict as sp
from directed_geometry import check


def encode(x, trees):
    """Emit ASCII batches. Every postorder row refers only to earlier IDs."""
    names = sorted(x["leaves"])
    n = len(names)
    ref = x["reference"]
    ids = {k: i for i, k in enumerate(names)}
    lines = [
        f"forecast1 {n} {len(ref)} {len(trees)}",
        ref,
        *[x["leaves"][name] for name in names],
    ]

    def encode_tree(tree):
        edges = []
        seen = set()

        def walk(t):
            if isinstance(t, str):
                check(t in ids and t not in seen, "wrong or repeated tip")
                seen.add(t)
                return ids[t]
            left, right = t
            a, b = walk(left), walk(right)
            edges.append(f"{a} {b}")
            return n + len(edges) - 1

        check(walk(tree) == 2 * n - 2 and len(seen) == n, "missing tip")
        return " ".join(edges)

    return ("\n".join(lines + [encode_tree(t) for t in trees]) + "\n").encode("ascii")


def cohort(q):
    old = q.parent / phase.HISTORY
    return [
        (
            old / "paid",
            "history/cases.tsv",
            "history/features.npz",
            "history/manifest.json",
        ),
        (old / "paid", "held/cases.tsv", "quartet/prices.npz", "quartet/freeze.json"),
        (old / "confirm/paid", "held/cases.tsv", "quartet/prices.npz", "freeze.json"),
        (q / "temporal", "held/cases.tsv", "prices.npz", "freeze.json"),
    ]


def prepare(q, verify):
    inputs = {}
    files = {}
    rows = []
    observed = set()
    for folder, roster, name, pin in cohort(q):
        inputs[str(folder / name)] = ep.pins(folder, [roster, name, pin])
        labels = sp.read_rows(folder / roster)
        lock = json.loads((folder / pin).read_bytes())
        ep.require_pins((folder / pin).parent, lock["files"])
        with np.load(folder / name) as arrays:
            codes = arrays["codes"]
            check(codes.shape == (len(labels), 50, 12), "wrong dimensions")
            frozen = {
                k: arrays[k]
                for k in (
                    "quartet_path",
                    "alternatives",
                    "depth_gain",
                    "nonbinary",
                    "path",
                )
                if k in arrays
            }
        begin = process_time()
        cost = 0.0
        for i, item in enumerate(labels):
            uid = item["uid"]
            check(uid not in observed, "duplicate case")
            observed.add(uid)
            x = ft.data("literal-" + uid)
            keys, ids, uses = np.unique(codes[i], return_index=True, return_counts=True)
            values = phase.panel(x, keys)
            gains = phase.depth(x, keys, values)
            valid = values[:, 0] > 0
            if "nonbinary" in frozen:
                check(
                    np.array_equal(~valid, frozen["nonbinary"][i].flat[ids]),
                    "nonbinary mismatch",
                )
                check(
                    np.array_equal(gains, frozen["depth_gain"][i].flat[ids]),
                    "fallback mismatch",
                )
            else:
                check(np.all(valid), "unresolved historical tree")
            if "quartet_path" in frozen:
                expected = np.hstack(
                    [
                        frozen["quartet_path"][i].reshape(-1, 5)[ids, 2:],
                        frozen["alternatives"][i].reshape(-1, 4)[ids],
                    ]
                )
                check(
                    np.array_equal(values[valid], expected[valid]),
                    "changed quartet response",
                )
            else:
                check(
                    np.array_equal(
                        values[:, 0], frozen["path"][i].reshape(600, -1)[ids, 4]
                    ),
                    "historical start mismatch",
                )
            t = process_time()
            calc = packed.packed(x)
            trees = [
                phase.tree.binary(ft.tree(x, *divmod(int(code), 256)), calc)
                for code in keys
            ]
            batch = [tree for tree in trees if tree is not None]
            check(len(batch) == valid.sum(), "invalid tree set")
            if batch:
                files[uid + ".txt"] = encode(x, batch)
            cost += process_time() - t
            index = 0
            for j, code in enumerate(keys):
                start, sixth, terminal, low, high, mean, ties = values[j]
                rows.append(
                    {
                        "uid": uid,
                        "code": int(code),
                        "uses": int(uses[j]),
                        "index": index if valid[j] else -1,
                        "start": int(start),
                        "sixth": int(sixth),
                        "terminal": int(terminal),
                        "low": int(low),
                        "high": int(high),
                        "sum": round(mean * max(1, ties)),
                        "ties": int(ties),
                        "deep_gain": int(gains[j]),
                    }
                )
                index += int(valid[j])
        print(
            folder / name,
            "CPU encode",
            cost,
            "including Python validation",
            process_time() - begin,
            flush=True,
        )
    check(len(observed) == 272, "cohort")
    files["words.tsv"] = ep.tsv(rows)
    files["manifest.json"] = ep.encode(
        {
            "source": ep.pins(ep.SOURCE, [*phase.SOURCES, "phase_temporal_batch.py"]),
            "inputs": inputs,
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(q / "temporal/batches", files, verify)
    print("ordered", len(rows), "unresolved", sum(r["index"] < 0 for r in rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.check)
