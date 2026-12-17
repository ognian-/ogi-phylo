"""Rebuild the post-quartet d10 bank and recheck all known replacements."""

import argparse
import json
from pathlib import Path

import numpy as np
from active_parity import restore
from construct_records import encode, require, sha
from construct_records_bank import Bank, decode, wire
from cursors_dual_search import expand
from scipy import sparse


def payload(labels):
    return [(sorted(u + v), c + p + q) for i, j, c, p, q, u, v in labels]


def load(prefix):
    d = np.load(prefix.with_suffix(".npz"))
    x = sparse.load_npz(prefix.with_suffix(".csr.npz"))
    require(x.shape == (len(d["B"]), 1441), "bank dimension")
    return Bank(667, 375, x, d["B"], {}), d


def save(prefix, b, d):
    active = d["active"][d["y"] > 1e-10]
    miss = np.flatnonzero(b.rhs - b.rows @ d["x"] > 1e-7)
    if len(miss):
        active = np.r_[active, miss]
        value, x, y, act = restore(b, b.rows, b.rhs, active, trace=True)
    else:
        x, y, act = d["x"], d["y"], d["active"]
        value = 375 + x[:667].sum()
    require(
        np.max(b.rhs - b.rows @ x) < 1e-6
        and np.min(y) > -1e-6
        and abs(value - 375 - b.rhs[act] @ y) < 1e-5,
        "full optimum",
    )
    sparse.save_npz(prefix.with_suffix(".csr.npz"), b.rows, compressed=False)
    np.savez(prefix.with_suffix(".npz"), B=b.rhs, active=act, y=y, x=x)
    print("full LP", value, len(b.rhs), flush=True)


def first(old, b, offset):
    path = old / "cover/transfer-pairs"
    p = json.loads((path / "replay.json").read_bytes())["pairs"]
    targets = {k for i, j, *_ in p for k in (i, j)}
    sites = {k: [] for k in targets}
    costs = {}
    for line in (path / "proof.txt").read_text().splitlines():
        if line.startswith("topology_certify_weight_row "):
            d = dict(s.split("=") for s in line.split()[2:])
            i = int(d["ordinal"])
            if i in targets:
                require(d["kind"] == "0" and d["denominator"] == "1", "unit projection")
                costs[i] = int(d["numerator"])
        if line.startswith("topology_certify_weight_site "):
            d = dict(s.split("=") for s in line.split()[2:])
            i = int(d["row"])
            if i in targets:
                require(d["numerator"] == d["denominator"] == "1", "coefficient")
                sites[i].append(int(d["site"]) - 1)
    ids = {}
    widths = np.diff(b.rows.indptr)
    for t in targets:
        for i in np.flatnonzero(
            (b.rhs[:offset] == costs[t]) & (widths[:offset] == len(sites[t]))
        ):
            lo, hi = b.rows.indptr[i : i + 2]
            if (
                b.rows.indices[lo:hi].tolist() == sites[t]
                and (b.rows.data[lo:hi] == 1).all()
            ):
                ids[t] = int(i)
                break
        require(t in ids, ("missing component", t))
    return [
        [ids[i], ids[j], r, costs[i], costs[j], sites[i], sites[j]] for i, j, r, _ in p
    ]


def survivors(b, p):
    require(np.all(b.objective(p) == 627), "replacement cost")
    return [int(np.sum(b.evaluate(p[i : i + 1]) < 0)) for i in range(len(p))]


def prepare(old, root):
    prefix = old / "growth/deeper"
    base = root / "base"
    b, d = load(prefix)
    offset = json.loads(prefix.with_suffix(".info").read_bytes())["prior"]
    plain = json.loads((old / "growth/quartet/pairs.extra").read_bytes())
    tail = first(old, b, offset)
    require(len(plain) == 2 and len(tail) == 8, "transfer pair count")
    pairs = plain + tail
    b = expand(b, payload(pairs))
    p = decode((old / "branch/transfers.points").read_bytes(), b"POINTS2")
    failed = survivors(b, p)
    x = p[np.array(failed) == 0]
    require(len(x) == 6 and len(b.rhs) == 993406, "baseline")
    (root / "seeds.points").write_bytes(wire(x))
    print("roster", failed, flush=True)
    (root / "first.extra").write_bytes(encode(pairs))
    (root / "base.info").write_bytes(
        encode(
            {"rows": len(b.rhs), "prior": offset, "misses": failed, "sha": sha(wire(x))}
        )
    )
    base.with_suffix(".extra").write_text(
        json.dumps(json.loads(prefix.with_suffix(".extra").read_bytes()) + pairs)
    )
    save(base, b, d)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("old", type=Path)
    cli.add_argument("root", type=Path)
    prepare(**vars(cli.parse_args()))
