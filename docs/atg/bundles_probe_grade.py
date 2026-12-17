"""Reconcile paid imports, suffixes and independent proof owners after a delayed offer."""

import argparse
from pathlib import Path

from bundles_panel_starts import audit
from bundles_probe_pay import SCHEDULE
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def trajectory(root, spec, prefix, parent, arm, paths):
    case = spec["case"]
    work = int(spec["work"])
    score = int(spec["admission"])
    lower = int(spec["floor"] or 0)
    previous = Path(spec["snapshot"])
    states = [(work, score)]
    replay = solve = 0.0
    verified = missing = verify_work = proof_work = 0
    trace = []
    endpoint = []
    for j, path in enumerate(paths):
        s, cp, jobs, prev = audit(path, spec, previous)
        require(s["before"] == score, "prefix did not survive")
        if j == 0:
            require(
                digest(path / "check.stdout") == prefix["receipt"]
                and digest(path / "run/LEDGER.jsonl") == prefix["ledger"],
                "different common restart",
            )
        else:
            verified += s["proofs"]
            missing += int(s["proofs"] == 0)
            verify_work += s["verify_work"]
            proof_work += s["proof_work"]
            replay += read(path / "check.json")["cpu_s"]
            solve += read(path / "solve.json")["cpu_s"]
        for p in cp:
            states.append((work + p["work"], p["price"]))
        work += s["work"]
        lower = max(lower, int(s["lower"] or 0))
        endpoint.append((work, lower, s["admission"]))
        previous = prev
        trace.extend(job["end"] for job in jobs)
        score = s["score"]
    require(
        len(trace) == 8 and trace[-1] == score and trace[1] == int(prefix["score"]),
        "missing jobs",
    )
    return {
        "case": case,
        "parent": parent,
        "arm": arm,
        "job2": trace[1],
        "arrival": endpoint[1][2],
        "score4": trace[3],
        "score6": trace[5],
        "score8": trace[7],
        "prefix_lower": endpoint[0][1] or "",
        "lower4": endpoint[1][1] or "",
        "lower": lower or "",
        "prefix_work": endpoint[0][0],
        "work": work,
        "verify_work": verify_work,
        "proof_work": proof_work,
        "proofs": verified,
        "missing": missing,
        "solve_cpu": solve,
        "check_cpu": replay,
        "trace": ",".join(map(str, trace)),
        **{
            f"score{cap}M": min(
                [int(spec["admission"]), *[v for w, v in states if w <= cap * 1000000]]
            )
            for cap in (64, 128, 256)
        },
    }


def grade(root, bridge, check):
    out = root / ("probe/bridge" if bridge else "probe")
    pin(out / "dispatch.json")
    specs = {r["case"]: r for r in read_rows(root / "panel/roster.tsv")}
    prefixes = {r["case"]: r for r in read_rows(root / "panel/none.tsv")}
    calls = read_rows(out / "calls.tsv")
    rows = []
    for c in sorted({r["case"] for r in calls}):
        first = Path(prefixes[c]["folder"])
        paths = [first, *[first.parent / name for name, _ in SCHEDULE]]
        controls = trajectory(root, specs[c], prefixes[c], "none", "none", paths)
        rows.append(controls)
        keys = sorted({(r["parent"], r["arm"]) for r in calls if r["case"] == c})
        require(len(keys) == (6 if bridge else 3), "cohort mismatch")
        for parent, arm in keys:
            paths = [first]
            pairs = [
                r
                for r in calls
                if (r["case"], r["parent"], r["arm"]) == (c, parent, arm)
            ]
            for p, (name, n) in zip(pairs, SCHEDULE, strict=True):
                path = Path(p["folder"])
                require(
                    path.name == name
                    and int(p["count"]) == n
                    and digest(path / "check.stdout") == p["receipt"]
                    and digest(path / "run/LEDGER.jsonl") == p["ledger"],
                    "wrong branch",
                )
                paths.append(path)
            rows.append(trajectory(root, specs[c], prefixes[c], parent, arm, paths))
        print(c, len(rows), flush=True)
    records = out / "results.tsv"
    table(records, rows, check=check or records.exists())
    seal(
        out / "audit.json",
        [out / "dispatch.json", out / "calls.tsv", records, Path(__file__)],
        check,
    )
    print(records, digest(records), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--bridge", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.root.resolve(), args.bridge, args.check)
