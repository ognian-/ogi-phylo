"""Reconstruct tight supports for every distinct quartet and replay their paired claims."""

import argparse
import json
import subprocess
from pathlib import Path

import numpy as np
from construct_records import require
from reach_records import attach_weights
from scipy import sparse


def recover(M, raw, t, u, v, w):
    mismatch = (raw[:, t] != raw[:, v]) | (raw[:, u] != raw[:, w])
    different = raw[:, t] != raw[:, u]
    return np.flatnonzero((M @ mismatch == 0) & (M @ different > 0))


def main(a):
    s = np.load(a.corners)
    rows = s["rows"]
    d = np.load(a.start.with_suffix(".npz"))
    A = sparse.load_npz(a.start.with_suffix(".csr.npz"))
    M = A[rows, :667]
    raw = np.load(a.raw)["raw"]
    x = d["x"][:667]
    rhs = d["B"]
    slack = M @ x - rhs[rows]
    pairs = {}
    for t, u, v, w in np.unique(s["corners"], axis=0):
        left = recover(M, raw, t, u, v, w)
        right = recover(M, raw, t, v, u, w)
        require(len(left) > 0 and len(right) > 0, "missing witness")
        l, r = sorted(int(rows[ids[np.argmin(slack[ids])]]) for ids in [left, right])
        pairs[l, r] = [
            l,
            r,
            1,
            int(rhs[l]),
            int(rhs[r]),
            A[l].indices.tolist(),
            A[r].indices.tolist(),
        ]
    print(
        "pairs",
        len(pairs),
        "distinct unordered quartets",
        len({tuple(sorted(x)) for x in s["corners"]}),
        flush=True,
    )
    a.out.mkdir()
    (a.out / "pairs.extra").write_text(json.dumps(list(pairs.values())))
    # The branch search reuses the parent matrix and separates both new rows.
    require(pairs, "no square claims")
    updated = dict(d)
    updated["B"] = np.r_[rhs, [sum(r[2:5]) for r in pairs.values()]]
    np.savez(a.out / "pairs.npz", **updated)
    prior = (a.base / "proof.txt").read_text()
    n = int(prior.split(" weight_rows=")[1].split()[0])
    rows = sorted({j for pair in pairs for j in pair})
    weights = {tuple(A[i].indices.tolist()): int(rhs[i]) for i in rows}
    require(len(weights) == len(rows), "aliases")
    prior = attach_weights(prior, weights, n)
    lines = prior.splitlines(True)
    pos = next(
        i
        for i, text in enumerate(lines)
        if " kind=g " in text and text.startswith("topology_certify_hybrid ")
    )
    top = int(lines[pos].split(" ordinal=")[1].split()[0])
    require(
        lines[pos + 1].startswith("topology_certify_end "), "expected one rounded row"
    )
    lines[pos] = lines[pos].replace(f"ordinal={top} ", f"ordinal={top + len(pairs)} ")
    lines[1] = lines[1].replace(
        f"hybrid_rows={top + 1} ", f"hybrid_rows={top + len(pairs) + 1} "
    )
    lines[pos:pos] = [
        f"topology_certify_hybrid S ordinal={top + i} kind=r index=1 n=0 d=1 terms={n + rows.index(l)}:{n + rows.index(r)}\n"
        for i, (l, r) in enumerate(pairs)
    ]
    (a.out / "proof.txt").write_text("".join(lines))
    for f in ("source.pb", "verify.l3"):
        (a.out / f).write_bytes((a.base / f).read_bytes())
    p = subprocess.run(
        [a.binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=a.out,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    (a.out / "verify.log").write_bytes(p.stdout)
    print(p.stdout.decode())
    require(
        p.returncode == 0
        and b"accepted=1" in p.stdout
        and b"lower_bound=627 " in p.stdout,
        "corner control rejected",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("start", "corners", "raw", "base", "out", "binary"):
        cli.add_argument(name, type=Path)
    main(cli.parse_args())
