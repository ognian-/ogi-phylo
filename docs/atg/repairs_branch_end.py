"""Last incremental pricing check and exact coverage by discovery family."""

import argparse
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from construct_records import encode, require
from construct_records_bank import decode
from repairs_branch import claim, read, roster, write_panel


def study(old, root):
    b = root / "branch"
    pts = roster(old / "branch")
    origins = decode((old / "branch/final.points").read_bytes(), b"POINTS2")
    extra = decode((b / "moves.points").read_bytes(), b"POINTS2")
    fresh = np.vstack(
        [
            decode((b / p).read_bytes(), b"POINTS2")
            for p in ("initial.point", "alt.point")
        ]
    )
    behind = np.vstack((pts, extra))
    require(
        len(pts) == 1226
        and len(extra) == 48
        and np.all(extra[:, :667].sum(axis=1) == 253),
        "panel",
    )
    prior = read(b / "cross.hits")
    require(np.sum(np.asarray(prior) == 0) == 12, "cross panel")
    idx = np.flatnonzero(np.asarray(prior) == 0)
    require(
        np.array_equal(pts[idx], decode((b / "cross.points").read_bytes(), b"POINTS2")),
        "panel IDs",
    )
    stats = {}
    for s in ("pair", "mixed", "core", "second", "edit", "revisit", "beam", "cross"):
        data = read(b / (s + ".info"))
        hit = np.asarray(read(b / (s + ".hits")))
        x = pts[hit == 0, :667]
        common = x[:, None, :] - origins[None, :, :667]
        ties = np.abs(common).sum(axis=2) == 1
        sites = {
            int(j): int(np.count_nonzero(common[:, :, j][ties] == 1))
            for j in np.flatnonzero((common[ties] > 0).any(axis=0))
        }
        require(data["alive"] == len(x), "stage")
        stats[s] = {
            "alive": len(x),
            "sites": sites,
            "family": data["family"],
            "LP": data["objective"],
            "rows": data["rows"],
        }
    hits = np.r_[prior, np.zeros(len(extra), dtype=np.int64)]
    rows = []
    for f in (
        "growth/beams.extra",
        "triples/beam.json",
        "triples/cross.json",
        "dual/beam-4.json",
        "dual/beam-5.json",
    ):
        menu = read(root / f)
        if f.startswith("triples/"):
            menu = [[*r, "u"] for r in menu]
        delta = [claim(row) for row in menu]
        if delta:
            A = incidence([u for u, v in delta], 667)
            rhs = np.array([v for u, v in delta])
            hits += np.count_nonzero(A @ behind[:, :667].T < rhs[:, None], axis=0)
        rows.extend(menu)
        print(f, len(menu), sum(hits[: len(pts)] == 0), sum(hits[len(pts) :] == 0))
    x = behind[hits == 0]
    write_panel(b / "last", x)
    report = {
        "prior": int(sum(hits[: len(pts)] == 0)),
        "new": int(sum(hits[len(pts) :] == 0)),
        "stages": stats,
        "trials": len(rows),
        "unseen": [
            int(np.abs(pts[:, :667] - y[:667]).sum(axis=1).min() // 2) for y in fresh
        ],
        "sites": {},
    }
    for name, q in [
        ("founders", pts),
        ("prior", pts[idx]),
        ("initial", fresh[:1]),
        ("alt", fresh[1:]),
        ("moves", extra),
        ("remaining", x),
    ]:
        report["sites"][name] = {
            "372": sorted(set(q[:, 371].tolist())),
            "411": sorted(set(q[:, 410].tolist())),
        }
    print(report["prior"], report["new"], report["sites"])
    (b / "last.json").write_bytes(encode(report))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("old", type=Path)
    cli.add_argument("root", type=Path)
    study(**vars(cli.parse_args()))
