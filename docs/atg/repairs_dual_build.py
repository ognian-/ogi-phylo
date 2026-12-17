"""Price admissible single-insertion completions of charged primitive supports with a site removed."""

import json
import time
from collections import Counter

import numpy as np
from alternatives_dual import save
from cursors_growth_pairs import prices
from repairs_dual_exchange import cli, initial


def informative(raw):
    return [i for i, v in enumerate(raw) if len(v) - np.bincount(v).max() > v.max()]


def run(a):
    t = time.process_time()
    keys, terms, sites, origins = initial(a.parent)
    raw = np.load(a.previous / "dual/base.npz")["raw"]
    arms = informative(raw)
    known = {
        tuple(k): v for k, v in json.loads((a.folder / "drop.prices").read_bytes())
    }
    counter = Counter(
        tuple(t for t in s if t != j)
        for term in terms
        for s in term
        for j in sites
        if j in s
    )
    print("choices", len(arms), "cores", len(counter), flush=True)
    total = np.zeros(5, dtype=np.int64)
    with (a.folder / "insert.ndjson").open("w") as f:
        for i, k in enumerate(sorted(counter, key=lambda u: (-counter[u], u))):
            if i % 60 == 0:
                batch = []
            for j in arms:
                if j in k:
                    continue
                target = tuple(sorted(k + (j,)))
                if target not in known:
                    known[target] = 0
                    batch.append(target)
            if (i % 60 == 59 or i == len(counter) - 1) and batch:
                _M, _, _, charge, stats = prices(
                    a.previous / "growth", raw, batch, raw.max(1).astype(int)
                )
                total += stats
                f.write(
                    json.dumps(
                        [i, [[k, int(v)] for k, v in zip(batch, charge, strict=True)]],
                        separators=(",", ":"),
                    )
                    + "\n"
                )
                f.flush()
                print(i, total.tolist(), time.process_time() - t, flush=True)
    save(
        a.folder / "insert.info",
        {
            "origins": len(origins),
            "keys": len(keys),
            "arms": len(arms),
            "stats": total.tolist(),
            "cpu": time.process_time() - t,
        },
    )


if __name__ == "__main__":
    run(cli().parse_args())
