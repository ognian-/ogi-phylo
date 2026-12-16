"""Founder-level costs, policy contrasts and access to additional path offers."""

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from geo_actions import affinity
from resume_policy_audit import audit
from resume_policy_plan import PLAN
from resume_policy_run import SCOPES, launch


def contrast(deltas):
    n = len(deltas)
    result = {
        "n": n,
        "saving": sum(deltas),
        "wins": sum(x > 0 for x in deltas),
        "ties": deltas.count(0),
        "losses": sum(x < 0 for x in deltas),
    }
    if n:
        draws = np.random.default_rng(2784).choice(deltas, (5000, n), replace=True)
        lo, hi = np.quantile(draws.mean(axis=1), [0.025, 0.975])
        result.update(mean=sum(deltas) / n, lo=float(lo), hi=float(hi))
    return result


def group(rows):
    groups = defaultdict(dict)
    for r in rows:
        key = r["method"], r["slice"]
        require(key not in groups[r["case"]], "duplicate trajectory")
        groups[r["case"]][key] = r
    arms = set(product(PLAN["schedules"], PLAN["slices"]))
    for matched in groups.values():
        require(
            set(matched) == arms
            and len({r["arrival"] for r in matched.values()}) == 1
            and len({r["previous_lower"] for r in matched.values()}) == 1,
            "unmatched trajectories",
        )
    return groups


def contrasts(groups):
    out = []
    tests = []
    for k in PLAN["slices"]:
        tests.extend([((m, k), ("ordinary", k)) for m in ("one", "five", "resume")])
        tests.extend([(("resume", k), (m, k)) for m in ("one", "five")])
    tests.extend([((m, 1), (m, 2)) for m in PLAN["schedules"]])
    for candidate, control in tests:
        pairs = [(g[candidate], g[control]) for g in groups.values()]
        saved = [b["score"] - a["score"] for a, b in pairs]
        paired = [(a, b) for a, b in pairs if "work" in a and "work" in b]
        out.append(
            {
                "method": candidate[0],
                "slice": candidate[1],
                "control": control[0],
                "control_slice": control[1],
                **contrast(saved),
                "paid_pairs": len(paired),
                "work_saved": sum(b["work"] - a["work"] for a, b in paired),
                "cheaper": sum(a["work"] < b["work"] for a, b in paired),
                "joint_wins": sum(
                    a["score"] < b["score"] and a["work"] < b["work"] for a, b in paired
                ),
            }
        )
    return out


def summarize(rows):
    out = []
    for m, k in product(PLAN["schedules"], PLAN["slices"]):
        cohort = [r for r in rows if r["method"] == m and r["slice"] == k]
        paid = [r for r in cohort if "work" in r]
        totals = {
            name: sum(r[name] for r in paid)
            for name in (
                "work",
                "all_work",
                "jobs",
                "rounds",
                "producer_work",
                "publication_work",
                "trace_work",
                "membership_work",
                "profile_work",
                "chart_work",
                "proof_work",
                "verify_work",
                "paths",
                "checked_paths",
                "prefixes",
                "step_work",
                "step_publication",
                "step_saved",
                "step_resumed",
                "step_reused",
                "resumed_work",
            )
        }
        out.append(
            {
                "method": m,
                "slice": k,
                "n": len(cohort),
                "dispatch_unresolved": len(cohort) - len(paid),
                "native_unresolved": sum(r["status"] == "unresolved" for r in paid),
                "arrival": sum(r["arrival"] for r in cohort),
                "score": sum(r["score"] for r in cohort),
                "improved": sum(r["score"] < r["arrival"] for r in cohort),
                "complete_jobs": sum(r["jobs"] == PLAN["jobs"] for r in paid),
                "exposed": sum(r["paths"] > 0 for r in paid),
                "prior": sum(r["previous_lower"] != "" for r in cohort),
                "fresh": sum(r["live_lower"] is not None for r in paid),
                "retained": sum(r["lower"] != "" for r in cohort),
                "higher": sum(
                    r["previous_lower"] != ""
                    and int(r["lower"]) > int(r["previous_lower"])
                    for r in cohort
                ),
                "prior_stronger": sum(
                    r["previous_lower"] != ""
                    and r["live_lower"] is not None
                    and int(r["previous_lower"]) > r["live_lower"]
                    for r in paid
                ),
                "max_used": max((r["work"] for r in paid), default=0),
                "max_path": max((r["max_path_work"] for r in paid), default=0),
                **totals,
                "solve_cpu": round(sum(r["solve_cpu"] for r in cohort), 4),
                "check_cpu": round(sum(r["check_cpu"] for r in paid), 4),
                "peak_rss_kib": max((r["rss_kib"] for r in paid), default=0),
            }
        )
    return out


def gain(job):
    return int(job["input"]) - int(job["offered"]) if job["verified"] else 0


def first_steps(groups, jobs):
    """Align the first paths attempt only. Later jobs can see different grammars."""
    first = {
        (j["case"], j["method"], j["slice"]): j
        for j in jobs
        if j["job"] == 1 and j["kind"] == "paths"
    }
    out = []
    for case, matched in groups.items():
        for k in PLAN["slices"]:
            if not all((case, m, k) in first for m in ("one", "five", "resume")):
                continue
            one, five, resume = [first[case, m, k] for m in ("one", "five", "resume")]
            require(
                one["input"] == five["input"] == resume["input"],
                "unmatched first attempt",
            )
            out.append(
                {
                    "case": case,
                    "slice": k,
                    "start": one["input"],
                    "one": gain(one),
                    "five": gain(five),
                    "resume": gain(resume),
                    "step": resume["step_gain"],
                    "saved": resume["step_saved"],
                    "resumed": resume["step_resumed"],
                    "five_extra": gain(five) - gain(resume),
                    "resume_extra": gain(resume) - resume["step_gain"],
                    "work_one": one["work"],
                    "work_five": five["work"],
                    "work_resume": resume["work"],
                    "terminal_saving_vs_five": matched["five", k]["score"]
                    - matched["resume", k]["score"],
                    "terminal_saving_vs_one": matched["one", k]["score"]
                    - matched["resume", k]["score"],
                }
            )
    return out


def mechanism(jobs):
    """Describe work and marginal checked gains on jobs actually reached."""
    cells = defaultdict(list)
    for j in jobs:
        if j["method"] != "resume" or j["kind"] != "paths":
            continue
        if j["step_resumed"]:
            bucket = "resume_saved" if j["step_saved"] else "resume_flat"
        elif j["step_saved"]:
            bucket = "harvest"
        else:
            bucket = "other"
        cells[j["slice"], bucket].append(j)
    output = []
    for (k, name), items in sorted(cells.items()):
        extra = [gain(j) - j["step_gain"] for j in items]
        require(min(extra) >= 0, "lost a checked step")
        output.append(
            {
                "slice": k,
                "branch": name,
                "jobs": len(items),
                "cases": len({j["case"] for j in items}),
                "saved": sum(j["step_saved"] for j in items),
                "reused": sum(j["step_reused"] for j in items),
                "verified": sum(j["verified"] for j in items),
                "step_gain": sum(j["step_gain"] for j in items),
                "extra_gain": sum(extra),
                "extra_strict": sum(x > 0 for x in extra),
                "step_work": sum(j["step_work"] for j in items),
                "resumed_work": sum(j["resumed_work"] for j in items),
                "step_publication": sum(j["step_publication"] for j in items),
                "publication": sum(j["publication_work"] for j in items),
            }
        )
    return output


def cadence(groups, jobs):
    """Compare actual producer paths at matched inputs and checkpoint lengths."""
    observed = defaultdict(list)
    for j in jobs:
        observed[j["case"], j["method"], j["slice"]].append(
            tuple(
                j[k]
                for k in (
                    "kind",
                    "depth",
                    "generation",
                    "input",
                    "offered",
                    "work",
                    "publication_work",
                    "step_gain",
                    "step_saved",
                    "step_resumed",
                )
            )
        )
    rows = []
    for case, matched in groups.items():
        for m in PLAN["schedules"]:
            a, b = matched[m, 1], matched[m, 2]
            if "work" not in a or "work" not in b:
                continue
            one, two = observed[case, m, 1], observed[case, m, 2]
            common = next(
                (i for i, (l, r) in enumerate(zip(one, two, strict=False)) if l != r),
                min(len(one), len(two)),
            )
            rows.append(
                {
                    "case": case,
                    "method": m,
                    "common": common,
                    "same": int(one == two),
                    "jobs_one": len(one),
                    "jobs_two": len(two),
                    "score_one": a["score"],
                    "score_two": b["score"],
                    "stop_one": a["stop"],
                    "stop_two": b["stop"],
                    "work_saved_by_pair": a["work"] - b["work"],
                    "profile_saved_by_pair": a["profile_work"] - b["profile_work"],
                }
            )
    return rows


def score_owner(task):
    q, install, owner, cpu = task
    return [
        audit(q, install, owner, m, k, cpu)
        for m, k in product(PLAN["schedules"], PLAN["slices"])
    ]


def grade(q, scope, cpus, check):
    root = q / "policy" / scope
    install = Path(read(root / "launch.json")["install"])
    owners = launch(q, install, scope, True)
    tasks = [(q, install, r, cpus[i % len(cpus)]) for i, r in enumerate(owners)]
    with ProcessPoolExecutor(max_workers=len(cpus)) as pool:
        data = [d for matched in pool.map(score_owner, tasks) for d in matched]
    data.sort(key=lambda d: (d[0]["case"], d[0]["method"], d[0]["slice"]))
    rows = [d[0] for d in data]
    barriers = [r for d in data for r in d[1]]
    jobs = [j for d in data for j in d[2]]
    groups = group(rows)
    files = {
        "history": rows,
        "checkpoints": barriers,
        "jobs": jobs,
        "summary": summarize(rows),
        "first": first_steps(groups, jobs),
        "mechanism": mechanism(jobs),
        "cadence": cadence(groups, jobs),
    }
    if scope == "fresh":
        files["comparisons"] = contrasts(groups)
    for name, records in files.items():
        path = root / (name + ".tsv")
        table(path, records, check=check or path.exists())
        print(scope, name, len(records), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--scopes", choices=SCOPES, nargs="+", default=SCOPES)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for scope in args.scopes:
        grade(args.archive.resolve(), scope, affinity(args.cpus), args.check)
