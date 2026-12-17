"""Loop component refinement on the full candidate bank and new label growth."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from reversals_growth_closure import price
from reversals_growth_extend import propose
from stitches_growth_grade import chunks


def run(a):
    t = monotonic()
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    x = chunks(a.branch / a.phase)[ids, :667]
    costs = d["costs"] + x
    raw = d["raw"]
    groups = np.load(a.labels).astype(np.int32)
    rows = d["packed"]
    for k, i in enumerate(ids[: a.limit]):
        file = a.out.with_suffix(f".{i}.json")
        history = []
        g = groups[k]
        seen = set()
        extra = []
        for z in range(a.passes):
            p = propose(a.lib, g, costs[k], z + 1, a.loops)
            for row in p:
                s = tuple(map(int, row[1 : 1 + row[0]]))
                if s in seen:
                    continue
                seen.add(s)
                extra.append(row)
            start = len(history)
            pool = np.vstack([np.asarray(extra), rows]) if a.full else np.asarray(extra)
            hit = False
            for b in range(0, len(pool), 10000):
                batch = pool[b : b + 10000]
                f, why = price(a.lib, g, raw, batch, costs[k], 2)
                for r in np.flatnonzero(f.any(axis=1) | why):
                    s = batch[r, 1 : 1 + batch[r, 0]].tolist()
                    history.append(
                        [s, [s[j] for j in np.flatnonzero(f[r])], int(why[r])]
                    )
                    if why[r]:
                        hit = True
                        break
                if hit:
                    break
            print(
                i,
                z,
                len(pool),
                len(history) - start,
                hit,
                int(np.sum(g.max(axis=1) < costs[k])),
                round(monotonic() - t, 1),
                flush=True,
            )
            file.write_text(json.dumps(history))
            np.save(a.out.with_suffix(".npy"), groups)
            if hit:
                break
        print(
            "end",
            i,
            len(history),
            history[-1:] if hit else [],
            round(monotonic() - t, 1),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "branch", "labels", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int, default=3)
    cli.add_argument("--passes", type=int, default=3)
    cli.add_argument("--loops", type=int, default=3)
    cli.add_argument("--full", action="store_true")
    run(cli.parse_args())
