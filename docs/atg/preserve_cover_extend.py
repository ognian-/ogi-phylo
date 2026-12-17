"""Cross-price transfer points after a prefix-preserving append of site supports."""

import argparse
import json
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from construct_records import require
from construct_records_bank import decode, wire
from foundry_parity_round import round_pairs
from preserve_cover import load
from scipy.sparse import save_npz, vstack


def extend(work, old, new):
    A, B = load(work, old.name)
    n = len(np.load(old.with_suffix(".npz"))["B"])
    prior = old.with_suffix(".json").read_bytes().rstrip()
    current = new.with_suffix(".json").read_bytes().rstrip()
    require(
        prior.endswith(b"]") and current.startswith(prior[:-1]), "changed support order"
    )
    append = current[len(prior) - 1 :]
    require(append == b"]" or append.startswith(b","), "incomplete append")
    extra = json.loads(b"[" + append.lstrip(b","))
    h = np.load(new.with_suffix(".npz"))["B"]
    require(
        len(h) == n + len(extra) and np.array_equal(B[:n], h[:n]), "old rows changed"
    )
    A = A[:n]
    if extra:
        coords = [r for r, _ in extra]
        require(
            all(
                r and sorted(set(r)) == r and 0 <= min(r) <= max(r) < 667
                for r in coords
            ),
            "bad support",
        )
        require(np.array_equal(h[n:], [v for _, v in extra]), "append debit changed")
        A = vstack([A, incidence(coords, 1441)], format="csr")
    cuts = json.loads(new.with_name(new.name + "-round.json").read_text())
    require(
        all(t and sorted(set(t)) == t and 0 <= min(t) <= max(t) < len(h) for t in cuts),
        "bad terms",
    )
    M, rhs = round_pairs(A, h, incidence(cuts, len(h)))
    A = vstack([A, M], format="csr")
    B = np.r_[h, rhs]
    require(
        np.array_equal(B, np.load(new.with_name(new.name + "-round.npz"))["B"]),
        "changed cuts",
    )
    return A, B


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("old", type=Path)
    p.add_argument("new", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("points", type=Path, nargs="+")
    p.add_argument("--cache", action="store_true")
    a = p.parse_args()
    A, B = extend(a.work, a.old, a.new)
    print("model", A.shape, flush=True)
    if a.cache:
        save_npz(a.work / (a.new.name + ".npz"), A, compressed=False)
        np.savez(a.work / (a.new.name + "-model.npz"), B=B)
    prior = set()
    found = []
    for src in a.points:
        pts = decode(src.read_bytes(), b"POINTS2")
        require(
            (
                (pts[:, :667].sum(axis=1) == 250)
                & (pts.min(axis=1) >= 0)
                & (pts.max(axis=1) <= 250)
            ).all(),
            "foreign points",
        )
        ok = new = 0
        for x in pts:
            key = x.tobytes()
            if (A @ x < B).any():
                continue
            ok += 1
            if key not in prior:
                prior.add(key)
                found.append(x)
                new += 1
        print(src.name, len(pts), ok, new, len(prior), flush=True)
    if found:
        a.out.write_bytes(wire(np.stack(found[-64:])))
