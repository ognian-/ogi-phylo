"""Reproduce the paired histories and dynamic reserve audit from immutable receipts."""

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

from frontier_actions import digest, read, require, table
from reach_policy_audit import inspect
from reach_policy_plan import ARMS, OLD, PANELS
from reach_policy_run import launch, options
from survive_predict import read_rows


def previous(archive, panel):
    prior = defaultdict(list)
    for row in read_rows(archive.parent / OLD / "policy/historical/jobs.tsv"):
        if row["method"] == "resume" and int(row["slice"]) == PANELS[panel]["slice"]:
            prior[row["case"]].append(row)
    return prior


def prefix(a, b):
    keys = (
        "job",
        "kind",
        "depth",
        "generation",
        "input",
        "offered",
        "verified",
        "offers",
        "work",
        "publication_work",
        "step_gain",
        "step_resumed",
        "stop",
    )
    for n, (x, y) in enumerate(zip(a, b, strict=False)):
        if any(str(x[k]) != str(y[k]) for k in keys):
            return n
    return min(len(a), len(b))


def paired(rows, jobs, prior):
    by_arm = {(r["case"], r["arm"]): r for r in rows}
    seq = defaultdict(list)
    for j in jobs:
        seq[j["case"], j["arm"]].append(j)
    out = []
    for case in sorted({r["case"] for r in rows}):
        matched = [by_arm[case, k] for k in ARMS]
        require(
            len({(r["arrival"], r["prior"], r["cap"]) for r in matched}) == 1,
            "unpaired owners",
        )
        for arm, control in (
            ("regions", "base"),
            ("release", "base"),
            ("release", "regions"),
        ):
            new = by_arm[case, arm]
            ref = by_arm[case, control]
            left, right = seq[case, arm], seq[case, control]
            valid = "work" in new and "work" in ref
            pair = {
                "case": case,
                "arm": arm,
                "control": control,
                "complete": int(valid),
                "score_saving": ref["score"] - new["score"],
                "bound_gain": int(new["lower"]) - int(ref["lower"]),
                "common_jobs": prefix(left, right),
                "control_jobs": len(right),
                "jobs": len(left),
                "old_jobs": len(prior[case]),
                "matches_old": prefix(prior[case], seq[case, "base"]),
            }
            if valid:
                pair.update(
                    extra_work=new["work"] - ref["work"],
                    extra_jobs=len(left) - len(right),
                    extra_proposals=new["proposals"] - ref["proposals"],
                    extra_admitted=new["admitted"] - ref["admitted"],
                )
            out.append(pair)
    return out


def totals(rows):
    names = (
        "work",
        "producer_work",
        "profile_work",
        "publication_work",
        "membership_work",
        "chart_work",
        "trace_work",
        "proof_work",
        "verify_work",
        "regional_work",
        "exchange_work",
        "jobs",
        "rounds",
        "regional",
        "exchange",
        "proposals",
        "admitted",
        "screened",
        "refused",
        "strict",
        "recombined",
        "transfers",
        "to_producer",
        "search_over_count",
        "pending",
    )
    out = []
    for arm in ARMS:
        all_rows = [r for r in rows if r["arm"] == arm]
        paid = [r for r in all_rows if "work" in r]
        out.append(
            {
                "arm": arm,
                "n": len(all_rows),
                "failed": len(all_rows) - len(paid),
                "checked_score": sum(r["score"] for r in all_rows),
                "score_changes": sum(r["score"] < r["arrival"] for r in all_rows),
                "stronger": sum(int(r["lower"]) > r["prior"] for r in all_rows),
                "live_floors": sum(r["live_lower"] is not None for r in paid),
                "retained": sum(bool(r["owner"]) for r in all_rows),
                "max_work": max((r["work"] for r in paid), default=0),
                "max_over_ns": max((r["search_max_over_ns"] for r in paid), default=0),
                "run_over_count": sum(r["solve_over_ns"] > 0 for r in all_rows),
                "run_max_over_ns": max(r["solve_over_ns"] for r in all_rows),
                "solve_cpu": round(sum(r["solve_cpu"] for r in all_rows), 4),
                "replay_cpu": round(sum(r["check_cpu"] or 0 for r in all_rows), 4),
                "rss_kib": max(r["rss_kib"] for r in all_rows),
                **{name: sum(r[name] for r in paid) for name in names},
            }
        )
    return out


def process(task):
    install, root, r, panel, cpu = task
    return [inspect(install, root, r, a, panel, cpu) for a in ARMS]


def grade(archive, root, panels, cpus, check):
    install = Path(read(root / "launch.json")["install"])
    owners = launch(archive, root, install, True)
    grade_owners(archive, root, panels, cpus, check, install, owners)


def grade_owners(archive, root, panels, cpus, check, install, owners):
    with ProcessPoolExecutor(max_workers=len(cpus)) as pool:
        for panel in panels:
            cases = PANELS[panel]["cases"]
            tasks = [
                (install, root, owners[c], panel, cpus[i % len(cpus)])
                for i, c in enumerate(cases)
            ]
            data = [r for group in pool.map(process, tasks) for r in group]
            rows = [r[0] for r in data]
            require(
                [(r["case"], r["arm"]) for r in rows] == list(product(cases, ARMS)),
                "wrong schedule",
            )
            out = {"history": rows, "summary": totals(rows)}
            for index, name in enumerate(
                ("checkpoints", "jobs", "offers", "transfers"), 1
            ):
                out[name] = [e for result in data for e in result[index]]
            out["pairs"] = paired(rows, out["jobs"], previous(archive, panel))
            for name, records in out.items():
                path = root / panel / (name + ".tsv")
                table(path, records, check=check or path.exists())
                print(panel, name, len(records), digest(path), flush=True)


if __name__ == "__main__":
    args = options(argparse.ArgumentParser(description=__doc__))
    grade(args.archive, args.root, args.panels, args.cpus, args.check)
