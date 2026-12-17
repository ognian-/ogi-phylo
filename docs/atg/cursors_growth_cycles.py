"""Refit exact candidate operands together with paired premiums."""

import json
from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import numpy as np
from construct_records import require
from cursors_dual_search import expand
from cursors_growth import state
from scipy import sparse


def assemble(s, claims):
    extra = []
    for l, r, k, L, R, x, z in claims:
        require(
            l < s.extent and r < s.extent and s.B[l] == L and s.B[r] == R and k >= 1,
            "ingredient cost",
        )
        extra.append((sorted(x + z), L + R + k))
    return expand(banks.Bank(s.bank.sites, s.bank.base, s.A, s.B, s.bank.labels), extra)


def solve(s, claims, pts, d, old):
    b = assemble(s, claims)
    n = len(s.B)
    active = d["active"][d["y"] > 1.0e-9]
    require(n >= old and active.max() + n - old < len(b.rhs), "foreign active rows")
    # New projections were inserted right before the common rounded suffix.
    active = active + (active >= old - len(s.cuts)) * (n - old)
    v, x, y, act = ap.restore(b, b.rows, b.rhs, active, trace=False)
    require(
        min(y) > -1.0e-6
        and np.max(b.rhs - b.rows @ x) < 1.0e-6
        and abs(v - b.base - b.rhs[act] @ y) < 1.0e-5,
        "fit",
    )
    misses = (b.rows @ pts.T < b.rhs[:, None]).sum(axis=0).tolist()
    print(
        "joint",
        len(b.rhs),
        v,
        len(claims),
        int(((act >= n) & (y > 1.0e-9)).sum()),
        misses,
        flush=True,
    )
    return b, {"x": x, "y": y, "active": act, "B": b.rhs}


def output(s, b, d, tag, claims):
    path = s.q / tag
    sparse.save_npz(path.with_suffix(".csr.npz"), b.rows, compressed=False)
    np.savez(path.with_suffix(".npz"), **d)
    path.with_suffix(".extra").write_text(json.dumps(claims))
    path.with_suffix(".info").write_text(
        json.dumps(
            {
                "prior": len(s.B),
                "rows": len(b.rhs),
                "added": float(b.base + d["x"][:667].sum()),
            }
        )
    )


def run(a):
    s = state(a)
    pts = np.vstack([banks.decode(p.read_bytes(), b"POINTS2") for p in a.points])
    claims = [row for f in a.claims for row in json.loads(f.read_text())]
    d = np.load(a.start)
    n = len(d["B"]) - len(claims)
    b, d = solve(s, claims, pts, d, n)
    output(s, b, d, a.name, claims)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("source")
    cli.add_argument("name")
    cli.add_argument("start", type=Path)
    cli.add_argument("claims", type=Path, nargs="+")
    cli.add_argument("--points", type=Path, nargs="+", required=True)
    run(cli.parse_args())
