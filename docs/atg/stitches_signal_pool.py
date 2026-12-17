"""Cross-price independently generated site targets against realized d10 witnesses."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from stitches_signal import PREVIOUS, digest, require, table
from survive_predict import read_rows


def delta(row):
    d = np.zeros(667, dtype=np.int16)
    if row["delta"]:
        for token in row["delta"].split(","):
            p, k = map(int, token.split("="))
            d[p - 1] += k
    return d


def save(path, text, check):
    if path.exists() or check:
        require(path.read_text() == text, "changed source")
    else:
        path.write_text(text)


def release(root, study, check):
    folder = root / "signal"
    files = sorted((root / "branch").glob(f"{study}*.points"))
    cost = np.loadtxt(root.parent / PREVIOUS / "signal/site629.txt", dtype=np.int16)
    repair = read_rows(folder / "last/hard-891903-20-16-631/choices.tsv")[2]
    trace = cost + delta(repair)
    require(trace.sum() == 256 and repair["kind"] == "repair", "631 control")
    save(folder / "site631.txt", " ".join(map(str, trace)) + "\n", check)
    pool = np.vstack(
        [np.loadtxt(f, skiprows=1, ndmin=2, dtype=np.int16) for f in files]
    )
    indices = np.unique(pool[:, :667], axis=0, return_index=True)[1]
    pool = pool[indices]
    target = pool[:, :667]
    require(np.all(target.sum(1) == 253), "wrong budget")
    print(
        study,
        len(target),
        "changes",
        Counter(np.maximum(cost - target, 0).sum(1).tolist()),
        flush=True,
    )
    records = {bytes(np.zeros(667, dtype=np.int16)): "home"}
    for cohort in ("last", "far"):
        for archive in sorted((folder / cohort).glob("*/verified.tsv")):
            for row in read_rows(archive):
                key = bytes(delta(row))
                records.setdefault(
                    key, cohort + "/" + archive.parent.name + "/" + row["id"]
                )
    vals = np.stack([np.frombuffer(k, dtype=np.int16) for k in records]) + cost
    changed = np.flatnonzero(
        np.any(target != cost, axis=0) | np.any(vals != cost, axis=0)
    )
    print(len(vals), "tree costs", len(changed), "sites", flush=True)
    endpoint = []
    costs = vals.sum(1) + 375
    bestE = np.zeros(len(target), dtype=int)
    for i, t in enumerate(target):
        gap = np.maximum(vals[:, changed] - t[changed], 0).sum(1)
        w = int(np.argmin(gap * 1000 + costs))
        bestE[i] = gap[w]
        endpoint.append(
            {
                "index": i,
                "start": gap[0],
                "closest": gap[w],
                "at629": min(gap[costs == 629]),
                "at630": min(gap[costs == 630]),
                "at631": min(gap[costs == 631]),
                "owner": list(records.values())[w],
            }
        )
    print(
        "min",
        Counter(bestE.tolist()),
        "at629",
        Counter(int(r["at629"]) for r in endpoint),
        flush=True,
    )
    path = folder / f"{study}-cross.tsv"
    table(path, endpoint, check=check or path.exists())
    select = sorted(
        range(len(target)),
        key=lambda i: (bestE[i], endpoint[i]["at629"], endpoint[i]["start"], i),
    )[:60]
    payload = f"POINTS2 {len(select)} {pool.shape[1]}\n" + "".join(
        " ".join(map(str, pool[i])) + "\n" for i in select
    )
    save(folder / f"{study}.points", payload, check)
    manifest = {
        "targets": {str(f): digest(f) for f in files},
        "selected": select,
        "pool": len(pool),
        "costs": len(vals),
    }
    save(
        folder / f"{study}.json",
        json.dumps(manifest, sort_keys=True, indent=2) + "\n",
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    release(a.archive.resolve(), a.study, a.check)
