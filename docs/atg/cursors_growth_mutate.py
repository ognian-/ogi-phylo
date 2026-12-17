"""Generate new cycle partners by dropping and substituting paid supports."""

import json
from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import numpy as np
from active_parity_project import incidence
from bundles_connect_fit import attach, save
from bundles_connect_follow import truncate
from construct_records import require
from cursors_branch_price import price
from cursors_growth import state
from cursors_growth_cycles import output, solve
from cursors_growth_pairs import prices
from preserve_growth_frontier import representative


def operands(d, claims, n, keys):
    ids = set()
    for i in d["active"][d["y"] > 1.0e-9]:
        if i >= n:
            ids.update(claims[i - n][:2])
        elif i in keys:
            ids.add(int(i))
    return sorted(i for i in ids if i in keys)


def mutate(sites, rows, rng, drops):
    seen = set()
    for r in rows:
        cores = [r] if len(r) < 32 else []
        if len(r) > 2:
            for j in rng.choice(r, min(drops, len(r)), replace=False):
                c = tuple(k for k in r if k != j)
                seen.add(c)
                cores.append(c)
        for c in cores:
            for k in sites:
                if k not in c:
                    seen.add(tuple(sorted((*c, k))))
    return sorted(seen)


def proposals(s, lib, d, claims, pts, known, rng, a):
    ids = operands(d, claims, len(s.B), s.keys)
    pivots = [s.keys[i] for i in ids]
    x = d["x"]
    sites = representative(s, x)
    keys = [key for key in mutate(sites, pivots, rng, a.drops) if key not in known]
    fresh = {}
    counts = np.zeros(5, dtype=np.int64)
    for j in range(0, len(keys), 20000):
        part = keys[j : j + 20000]
        A, _, _, charge, c = prices(s.q, s.raw, part, s.single)
        counts += c
        ok = (charge > 0) & (
            (A @ x[:667] < charge + 1.01)
            | (np.min(A @ pts[:, :667].T, axis=1) <= charge)
        )
        for i in np.flatnonzero(ok):
            fresh[part[i]] = int(charge[i])
    print("mutations", len(pivots), list(map(int, counts)), len(fresh), flush=True)
    pool = pivots + list(fresh)
    rhs = np.r_[s.B[ids], np.array(list(fresh.values()), dtype=np.int64)]
    A = incidence(pool, 667)
    gap = A @ x[:667] - rhs
    challenges = A @ pts[:, :667].T - rhs[:, None]
    q = np.zeros((len(pool), 65), np.int32)
    for i, r in enumerate(pool):
        q[i, : 1 + len(r)] = [len(r), *r]
    g = np.full((len(pool), 61), 1000, dtype=np.int16)
    g[:, : len(pts)] = challenges
    hits, stats = price(lib, s.raw, q, g, gap, len(pivots), True, 1000000)
    require(len(hits) < 1000000, "cycle pool truncated")
    participants = np.flatnonzero((gap < -1.0e-6) | (challenges.min(axis=1) < 0))
    keep = {pool[j]: int(rhs[j]) for j in participants if j >= len(pivots)}
    priority = gap[hits[:, 0]] + gap[hits[:, 1]] - hits[:, 2] - 0.16 * (hits[:, 3] > 0)
    new = []
    seen = {(min(r[0], r[1]), max(r[0], r[1])) for r in claims}
    start = s.extent
    for i in np.argsort(priority, kind="stable"):
        l, r, c = map(int, hits[i, :3])
        if r < len(pivots) and (ids[l], ids[r]) in seen:
            continue
        if r >= len(pivots):
            keep[pool[r]] = int(rhs[r])
        new.append([l, r, c])
        if len(new) >= a.keep:
            break
    print(
        "coupled",
        len(hits),
        stats.tolist(),
        len(participants),
        len(keep),
        len(new),
        flush=True,
    )
    for key in keep:
        known[key] = start
        start += 1
    for l, r, c in new:
        left, right = pool[l], pool[r]
        claims.append([ids[l], known[right], c, int(rhs[l]), int(rhs[r]), left, right])
    return keep


def run(a):
    s = state(a)
    pts = np.vstack([banks.decode(p.read_bytes(), b"POINTS2") for p in a.points])
    d = np.load(a.start.with_suffix(".npz"))
    claims = json.loads(a.start.with_suffix(".extra").read_text())
    known = {key: i for i, key in s.keys.items()}
    require(
        np.array_equal(d["B"][: len(s.B)], s.B)
        and len(d["B"]) == len(s.B) + len(claims),
        "starting bank",
    )
    rng = np.random.default_rng(a.seed)
    for k in range(a.rounds):
        tag = a.name + str(k)
        n = len(s.B)
        keep = proposals(s, a.lib, d, claims, pts, known, rng, a)
        if keep:
            truncate(s)
            s.append(list(keep), np.array(list(keep.values())))
            attach(s)
        (s.q / f"{tag}-offers.json").write_text(json.dumps(list(keep.items())))
        b, d = solve(s, claims, pts, d, n)
        if b.base + d["x"][:667].sum() > a.target + 0.0001:
            break
    output(s, b, d, a.name, claims)
    _, s.x, s.y, s.act = ap.restore(s.bank, s.A, s.B, s.act[s.y > 1.0e-9])
    save(s, a.name + "base")


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("source")
    cli.add_argument("name")
    cli.add_argument("start", type=Path)
    cli.add_argument("lib", type=Path)
    cli.add_argument("--points", type=Path, nargs="+", required=True)
    cli.add_argument("--keep", type=int, default=8000)
    cli.add_argument("--target", type=int, default=626)
    cli.add_argument("--rounds", type=int, default=6)
    cli.add_argument("--drops", type=int, default=3)
    cli.add_argument("--seed", type=int, default=129)
    run(cli.parse_args())
