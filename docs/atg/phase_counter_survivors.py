"""Look for integer solutions surviving a complete first round of q proposals."""

import argparse
import json
import multiprocessing
from itertools import combinations
from pathlib import Path

import phase_points as points
from phase_counter_trace import decode, encode, extract, point_file, require, sha
from phase_points_complete import augment, feasibility


def gather(q, trial, name, prior):
    bank = {}
    groups = {}
    for mode in ("counter", "shuffled"):
        folder = trial / (name + "-" + mode)
        audit = json.loads((folder / "audit.json").read_bytes())
        require(
            audit["trace"] == sha((folder / "trace.txt").read_bytes()), "changed trace"
        )
        training = decode(point_file(q / "records", name, mode))
        slates, _, _ = extract(folder, training)
        for stage, slate in slates.items():
            support = {
                tuple(sorted(a))
                for a, b in list(slate.values()) + list(prior.values())
                if b == 1
                and len(a) == 2
                and all(v == 1 and type(k) is int for k, v in a.items())
            }
            for (primitive, factors, rhs), (a, _) in slate.items():
                if not primitive:
                    require(
                        all(x in support for x in combinations(sorted(a), 2)),
                        "triangle missing edge",
                    )
                bank[(factors, rhs)] = (a, rhs)
            groups[mode, stage] = slate
    return bank, groups


def point_at_limit(rows, lower, base, old, seed):
    fixed = {k: v for k, v in old.items() if isinstance(k, tuple)}
    reduced = {}
    for key, (a, rhs) in rows.items():
        h = rhs - sum(v * fixed.get(k, 0) for k, v in a.items())
        if h > 0:
            reduced[key] = {k: v for k, v in a.items() if type(k) is int}, h
    for p in points.sample(reduced, lower - base, seed, 1):
        return p | fixed
    return next(points.sample(rows, lower - base, seed, 1), None)


def missed(row_set, p):
    return sum(
        sum(w * p.get(i, 0) for i, w in a.items()) < rhs for a, rhs in row_set.values()
    )


def find(conn, rows, goal, limit):
    point = next(iter(feasibility(rows, goal, limit)), None)
    conn.send(point)


def bounded(rows, goal, limit):
    # HiGHS may stay inside a single operation past its soft limit.
    context = multiprocessing.get_context("spawn")
    rx, tx = context.Pipe(False)
    with rx, tx:
        proc = context.Process(target=find, args=(tx, rows, goal, limit))
        proc.start()
        tx.close()
        if rx.poll(limit + 15):
            point = rx.recv()
            proc.join()
            require(proc.exitcode == 0, "solver failed")
            return point
        proc.kill()
        proc.join()
        print("No candidate by wall limit", flush=True)


def run(q, trial, name, check, limit):
    spec = points.specs(q.parent)[name]
    sites, base, rows, _ = points.basis(q.parent, spec)
    lower = int(spec["lower"])
    extra = augment(q.parent, spec, rows)
    offered, groups = gather(q, trial, name, rows)
    full = rows | extra | offered
    old = points.decode(
        json.loads((q / "points" / (name + ".json")).read_bytes())["points"][0]
    )
    suffix = "-feasible.json" if limit else "-survivor.json"
    path = trial / (name + suffix)
    if check:
        saved = json.loads(path.read_bytes())["point"]
        p = points.decode(saved) if saved else None
    elif limit:
        p = bounded(full, lower - base, limit)
    else:
        p = point_at_limit(full, lower, base, old, 16015 + int(name[1:]))
    if p:
        points.checked(sites, full, base, lower, [p])
    group = "feasible" if limit and name != "d1" else "complete"
    previous = q / "points" / group / (name + ".json")
    earlier = list(map(points.decode, json.loads(previous.read_bytes())["points"]))
    if earlier:
        points.checked(sites, rows | extra, base, lower, earlier)
    summary = {
        "case": name,
        "lower": lower,
        "prior": len(rows),
        "ordinary": len(extra),
        "additional": len(offered),
        "combined": len(full),
        "survives": bool(p),
        "missed": {
            mode + "-" + stage: [missed(slate, x) for x in earlier]
            for (mode, stage), slate in groups.items()
        },
    }
    print(summary, flush=True)
    data = encode({**summary, "point": list(p.items()) if p else None})
    if not check:
        with path.open("xb") as f:
            f.write(data)
    require(path.read_bytes() == data, "changed integer witness")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--trial", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--feasible", type=int, default=0)
    cli.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    args = cli.parse_args()
    q = args.archive.resolve()
    trial = args.trial or q / "counter/trial"
    for case in args.cases:
        run(q, trial, case, args.check, args.feasible)
