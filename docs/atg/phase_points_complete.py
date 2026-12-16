"""Check which archived hybrid obstructions survive ordinary bank restoration."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import phase_points as points
from flow_records import require
from response_proof import receipt


def augment(archive, spec, hybrid):
    folder = archive / spec["lower_owner"]
    source, proof = folder / "source.pb", folder / "proof.txt"
    h, rows = receipt(proof.read_text())
    _, extra = points.ordinary(source, proof, h, rows)
    # Match the ordinary bridge columns to occurrence representative ranks.
    # All unmentioned occurrence variables are fixed to zero, which can
    # only help since they occur with negative signs exclusively.
    for a, _ in hybrid.values():
        for k in a:
            if type(k) is tuple:
                extra["b", k[0]][0][k] = -1
    return extra


def feasibility(rows, goal, limit):
    milp = points.milp

    def solve(obj, *, options, **kwargs):
        return milp([0] * len(obj), options={**options, "time_limit": limit}, **kwargs)

    with patch.object(points, "milp", solve):
        return list(points.sample(rows, goal, 0, 1))


def verify(archive, folder, name, check, limit=0):
    spec = points.specs(archive)[name]
    sites, base, rows, kind = points.basis(archive, spec)
    require(kind == "stored-v5", "expected a hybrid proof")
    extra = augment(archive, spec, rows)
    lower = int(spec["lower"])
    given = json.loads((folder / f"{name}.json").read_bytes())
    original = list(map(points.decode, given["points"]))
    points.checked(sites, rows, base, lower, original)
    # Clear denominators once, then evaluate every point with integers.
    failures = [0] * len(original)
    for a, h in extra.values():
        d = points.hr.scaled(a, h)
        terms = [(s, int(c * d)) for s, c in a.items()]
        target = int(h * d)
        for i, p in enumerate(original):
            failures[i] += sum(c * p.get(s, 0) for s, c in terms) < target
    print(name, len(rows), len(extra), min(failures), max(failures), flush=True)
    full = rows | extra
    out = folder / ("feasible" if limit else "complete")
    out.mkdir(exist_ok=True)
    path = out / f"{name}.json"
    lifted = out / f"{name}.txt"
    if check:
        saved = json.loads(path.read_bytes())
        panel = list(map(points.decode, saved["points"]))
    elif limit:
        panel = feasibility(full, lower - base, limit)
    else:
        # Keep occurrence coordinates fixed, then remove them. A failure
        # can reflect a poor choice of coordinates or a solver timeout.
        occurrence = {k: y for k, y in original[0].items() if type(k) is tuple}
        reduced = {}
        for i, (a, h) in full.items():
            b = h - sum(c * occurrence.get(k, 0) for k, c in a.items())
            if b > 0:
                reduced[i] = {k: v for k, v in a.items() if type(k) is int}, b
                require(reduced[i][0], "constant contradiction")
        seed = 166600 + int(name[1:])
        panel = [p | occurrence for p in points.sample(reduced, lower - base, seed, 4)]
        if not panel:
            panel = list(points.sample(full, lower - base, seed, 4))
    info = {
        "case": name,
        "receipt": spec["lower_proof_sha256"],
        "missed": failures,
        "ordinary": len(extra),
        "rows": len(full),
        "points": [list(v.items()) for v in panel],
    }
    if panel:
        raw = points.checked(sites, full, base, lower, panel)
        info["file_sha256"] = points.sha(raw)
        if check:
            require(lifted.read_bytes() == raw, "projection mismatch")
        else:
            with lifted.open("xb") as f:
                f.write(raw)
    if check:
        require(json.loads(json.dumps(info)) == saved, "ledger mismatch")
    else:
        with path.open("x") as f:
            json.dump(info, f)
    print(name, len(panel), lower, flush=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--feasible", type=int, default=0)
    cli.add_argument("--archive", type=Path, default=points.hybrid.ARCHIVE)
    cli.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    args = cli.parse_args()
    for name in args.cases:
        verify(args.archive, args.folder, name, args.check, args.feasible)


if __name__ == "__main__":
    main()
