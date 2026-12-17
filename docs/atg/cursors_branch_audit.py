"""Reconstruct the disjoint and overlapping obstructions in the d10 study."""

import argparse
from collections import Counter, defaultdict, deque
from pathlib import Path

import numpy as np
from construct_records import encode, require
from reach_records import columns, data


def obstruction(raw, a, b):
    # Reconstruct a fundamental cycle basis by explicit breadth-first paths.
    groups = [{}, {}]
    forest = defaultdict(list)
    distinct = {}
    cycles = []
    for i, tip in enumerate(raw.T):
        u, v = (
            (k, groups[k].setdefault(tip[list(key)].tobytes(), len(groups[k])))
            for k, key in enumerate((a, b))
        )
        if (u, v) in distinct:
            continue
        distinct[u, v] = i
        via = {u: None}
        q = deque([u])
        while q and v not in via:
            node = q.popleft()
            for to, who in forest[node]:
                if to not in via:
                    via[to] = (node, who)
                    q.append(to)
        if v in via:
            trace = [i]
            while v != u:
                v, j = via[v]
                trace.append(j)
            cycles.append(trace)
        else:
            forest[u].append((v, i))
            forest[v].append((u, i))
    return {
        "distinct": len(distinct),
        "sides": list(map(len, groups)),
        "cycles": cycles,
    }


def run(root):
    source = root / "issued/source.pb"
    raw = np.array(columns(*data(source)), dtype=np.uint8)
    d = np.load(root / "inputs.npz")
    require(np.array_equal(raw, d["raw"]), "source")
    q, ids, deltas = d["packed"], d["id"], d["g"]
    example = []
    for i, j, r, c, w, h, l in np.load(root / "lp.npz")["hits"]:
        a, b = [q[t, 1 : q[t, 0] + 1].tolist() for t in (i, j)]
        obs = obstruction(raw, a, b)
        require(
            len(obs["cycles"]) == r
            and np.count_nonzero(deltas[i] + deltas[j] < r) == c,
            "obstruction replay",
        )
        if not h:
            example.append([int(ids[i]), int(ids[j]), int(c), obs])
    coordinates = defaultdict(list)
    records = []
    for line in (root / "issued/proof.txt").read_text().splitlines():
        if line.startswith("topology_certify_weight_site "):
            d = dict(x.split("=") for x in line.split()[2:])
            coordinates[int(d["row"])].append(int(d["site"]) - 1)
        if line.startswith("topology_certify_hybrid ") and " kind=r " in line:
            d = dict(x.split("=") for x in line.split()[2:])
            a, b = (coordinates[int(k)] for k in d["terms"].split(":"))
            obs = obstruction(raw, a, b)
            require(len(obs["cycles"]) >= int(d["index"]), "cycle claim")
            records.append(
                [int(d["ordinal"]), len(set(a) & set(b)), int(d["index"]), obs]
            )
    summary = {
        "disjoint": sum(h == 0 for i, h, r, o in records),
        "shared": sum(h > 0 for i, h, r, o in records),
        "rank": dict(Counter(r for i, h, r, o in records)),
        "lengths": dict(Counter(len(c) for i, h, r, o in records for c in o["cycles"])),
    }
    print(summary, example[:1], example[4:5], flush=True)
    (root / "cycles.json").write_bytes(
        encode({"original": example, "v6": records, "summary": summary})
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    run(**vars(cli.parse_args()))
