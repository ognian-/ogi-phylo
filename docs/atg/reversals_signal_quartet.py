"""Find short forced-path implications from per-site region equalities."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np

from repairs_signal import W

QUADS = [
    [(258, 151, 5, 2)],
    [(281, 44, 162, 81), (239, 234, 162, 81), (239, 234, 281, 44)],
    [(254, 151, 162, 12), (282, 234, 162, 12)],
]


def chain(parts, colors, quad):
    a, b, u, v = quad
    row = np.flatnonzero(parts[:, a] == parts[:, b])
    queue = [u]
    prev = {u: None}
    for x in queue:
        ids = row[colors[row, a] != colors[row, x]]
        for j in ids:
            for y in np.flatnonzero(parts[j] == parts[j, x]).tolist():
                if y in prev:
                    continue
                prev[y] = x, int(j)
                if y == v:
                    path = []
                    while y != u:
                        x, j = prev[y]
                        path.append((x, j, y))
                        y = x
                    return path[::-1]
                queue.append(y)
    return []


def inspect(root):
    raw = np.load(root.parent / W / "dual/base.npz")["raw"]
    for i, quads in enumerate(QUADS):
        snap = np.load(root / "dual" / f"prem{i}.npz")
        caps = snap["caps"]
        p = np.tile(np.arange(298, dtype=np.int32), (667, 1))
        p[caps == raw.max(1) + 1] = raw[caps == raw.max(1) + 1]
        for s, a, b, _ in snap["log"]:
            p[s, p[s] == p[s, b]] = p[s, a]
        for name, part in [("direct", p), ("bridge", p.copy()), ("all", snap["p"])]:
            if name == "bridge":
                for s, a, b, _ in snap["bridge"]:
                    part[s, part[s] == part[s, b]] = part[s, a]
            size = np.array([len(np.unique(v)) for v in part])
            for kind, color in [
                ("raw", raw),
                ("caps", np.where((size == caps)[:, None], part, raw)),
            ]:
                for q in quads:
                    for side, t in enumerate((q, (*q[2:], *q[:2]))):
                        r = chain(part, color, t)
                        if r:
                            print(i, name, kind, q, side, r, flush=True)
                            break


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    inspect(cli.parse_args().archive.resolve())
