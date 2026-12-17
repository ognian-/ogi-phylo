"""Enumerate all individual admissible completions after deleting a common repair position."""

import json
import time
from collections import defaultdict

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import require
from repairs_dual_build import informative
from repairs_dual_exchange import cli, initial, labels, rank


def loadkeys(folder):
    known = {
        tuple(k): int(v) for k, v in json.loads((folder / "drop.prices").read_bytes())
    }
    with (folder / "insert.ndjson").open() as f:
        for line in f:
            _i, items = json.loads(line)
            for k, v in items:
                require(tuple(k) not in known, "repeated support")
                known[tuple(k)] = int(v)
    return known


def variants(terms, sites):
    groups = defaultdict(set)
    for term in terms:
        for j in sites:
            deleted = tuple(tuple(i for i in k if i != j) for k in term)
            for p, k in enumerate(term):
                if j in k:
                    groups[deleted[p], j].add(deleted[:p] + deleted[p + 1 :])
    for (core, j), pairs in sorted(groups.items(), key=lambda z: (-len(z[1]), z[0])):
        yield core, j, sorted(pairs)


def run(a):
    t = time.process_time()
    _, terms, sites, x = initial(a.parent)
    raw = np.load(a.previous / "dual/base.npz")["raw"]
    arms = informative(raw)
    known = loadkeys(a.folder)
    keys = list(known)
    id = {k: j for j, k in enumerate(keys)}
    charges = np.fromiter(known.values(), np.int64)
    words = labels(raw, keys)
    print("support", len(keys), "cpu", time.process_time() - t, flush=True)
    # This map is used only for the separate discovery log. The complete sequence and labels
    # are independent of these full-panel scores.
    M = incidence(keys, 667)
    residual = (M @ x.T - charges[:, None]).astype(np.int32)
    lookup = M[:, sites].toarray().astype(np.uint8)
    agenda = []
    nums = []
    batches = []
    n = 0

    def flush():
        nonlocal n
        if not agenda:
            return
        z = np.vstack(agenda)
        agenda.clear()
        q = rank(a.parent / "triples/rank.so", words, z)
        n += len(z)
        i, j, k = z.T
        d = q - (residual[i] + residual[j] + residual[k]).min(axis=1)
        possible = np.flatnonzero((d > 0) & (q > 0))
        positive = possible[
            (lookup[i[possible]] + lookup[j[possible]] + lookup[k[possible]]).min(
                axis=1
            )
            < d[possible]
        ]
        nums.append([len(z), len(positive), int(np.sum(q > 0))])
        batches.append(np.column_stack([z, q.astype(np.uint32)]))
        if len(positive):
            champion = z[positive]
            with (a.folder / "swaps.ndjson").open("a") as f:
                for triple, r in zip(champion, q[positive], strict=True):
                    f.write(
                        json.dumps(
                            [
                                [keys[t] for t in triple],
                                charges[triple].tolist(),
                                int(r),
                            ],
                            separators=(",", ":"),
                        )
                        + "\n"
                    )
        print("batch", n, len(positive), time.process_time() - t, flush=True)

    require(not (a.folder / "swaps.ndjson").exists(), "immutable trial")
    pending = 0
    for core, j, pairs in variants(terms, sites):
        choices = np.array(
            [id[tuple(sorted(core + (i,)))] for i in arms if i != j and i not in core],
            np.uint32,
        )
        other = np.array([[id[u], id[v]] for u, v in pairs], np.uint32)
        z = np.column_stack(
            [np.tile(choices, len(other)), np.repeat(other, len(choices), axis=0)]
        )
        z = z[(z[:, 0] != z[:, 1]) & (z[:, 0] != z[:, 2]) & (z[:, 1] != z[:, 2])]
        agenda.append(z)
        pending += len(z)
        if pending >= 120000:
            flush()
            pending = 0
    flush()
    np.save(a.folder / "swaps.npy", np.vstack(batches))
    save(
        a.folder / "swaps.info",
        {"n": n, "batches": nums, "cpu": time.process_time() - t},
    )


if __name__ == "__main__":
    run(cli().parse_args())
