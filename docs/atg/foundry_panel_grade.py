"""Reconcile prospective paired outcomes under fixed jobs, equal native work and CPU tariffs."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from foundry_panel_runs import BASE, CASES, EXPOSE, GUIDED, SEED
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from realize_actions import SESSION
from response_schedule_lock import tariff
from survive_predict import read_rows

CAPS = (16, 32, 64, 128, 256)
WORK = (*SESSION, "construct_work", "profile_work", "proof_work", "verify_work")
ARMS = (*BASE, "refine", *GUIDED, *EXPOSE)


def load(q):
    root = q / "panel"
    files = [
        root / f"{name}.tsv"
        for name in ("roster", "segments", "checkpoints", "jobs", "guided-map")
    ]
    calls = {}
    for label in ("controls", "guided", "refine"):
        lock = root / (label + "-launch.json")
        pin(lock)
        paths = root / (label + "-calls.tsv")
        for r in read_rows(paths):
            require(r["folder"] not in calls, "duplicate dispatch")
            calls[r["folder"]] = r
        files.extend((lock, paths))
    costs = q / "policy/cost.tsv"
    transfer = q / "time/cost.json"
    files.extend(
        [
            costs,
            transfer,
            Path(__file__),
            Path(__file__).with_name("foundry_panel_audit.py"),
        ]
    )
    prediction = read(transfer)["cpu_s"] / len(CASES)
    acquisition = {r["case"]: int(r["process_ns"]) / 1e9 for r in read_rows(costs)}
    specs = {r["case"]: r for r in read_rows(files[0])}
    segments = defaultdict(list)
    for r in read_rows(files[1]):
        call = calls.pop(r["folder"])
        require(
            all(call[k] == r[k] for k in ("case", "arm", "ledger", "receipt")),
            "receipt not pinned",
        )
        require(int(r["work"]) == sum(int(r[k]) for k in WORK), "price components")
        segments[r["case"], r["arm"]].append({**r, **call})
    require(not calls, "omitted call")
    states = defaultdict(list)
    jobs = defaultdict(list)
    for source, store in ((files[2], states), (files[3], jobs)):
        for r in read_rows(source):
            store[r["folder"]].append(r)
    mapping = {(r["case"], r["arm"]): r["actual"] for r in read_rows(files[4])}
    nominated = {(r["case"], r["arm"]): r["parent"] for r in read_rows(files[4])}
    runs = []
    for arm in ARMS:
        for case in CASES[:16] if arm in EXPOSE else CASES:
            actual = mapping.get((case, arm), arm)
            cpu = (acquisition[case] if arm in GUIDED else 0) + (
                prediction if arm in ("spectral", "direct", "adaptive") else 0
            )
            runs.append(
                grade(
                    specs[case], arm, actual, cpu, segments[case, actual], states, jobs
                )
            )
            runs[-1]["nomination"] = (
                nominated.get((case, arm), "") or runs[-1]["action0"]
            )
    return files, runs


def grade(s, arm, actual, cpu, segments, states, jobs):
    case = s["case"]
    start = int(s["admission"])
    prefix = int(s["work"])
    work = prefix
    solve = float(s["solve_cpu"])
    replay = float(s["check_cpu"])
    floor = int(s["floor"] or 0)
    preparatory = tariff(round(cpu * 1e9))
    observed = []
    checkpoints = []
    components = dict.fromkeys(WORK, 0)
    fork = {}
    fork_start = 0
    decisions = {}
    n = 0
    score = start
    admitted = 0
    for segment in segments:
        folder = segment["folder"]
        name = segment["segment"]
        before = int(segment["before"])
        arrival = int(segment["admission"])
        if name == "tail2":
            require(observed[1]["end"] == segment["before"], "wrong common tail origin")
            fork = {
                "fork4": int(states[folder][-2]["price"]),
                "fork6": int(segment["score"]),
                "fork_native": fork_start + int(segment["work"]),
            }
            continue
        require(
            int(segment["stage"]) == n
            and before == score
            and len(jobs[folder]) == int(segment["count"]),
            "different treatment",
        )
        if name == "step0":
            initial = arrival
        if name in ("step0", "step2"):
            decisions[f"action{n}"] = segment["parent"] or "-"
            decisions[f"after{n}"] = segment["after"]
            decisions[f"budget{n}"] = segment["cap"]
        if name == "tail4":
            require(
                int(segment["cap"]) == 5000000
                and segment["after"] == "0"
                and not segment["parent"],
                "different suffix",
            )
        admitted += before - arrival
        score = int(segment["score"])
        floor = max(floor, int(segment["lower"] or 0))
        solve += float(segment["solve_cpu"])
        replay += float(segment["check_cpu"])
        for k in WORK:
            components[k] += int(segment[k])
        for r in states[folder]:
            charge = work + int(r["work"])
            funded = charge + preparatory
            full = funded + tariff(round(replay * 1e9))
            checkpoints.append(
                (int(r["price"]), n + int(r["jobs"]), charge, funded, full)
            )
        observed.extend(jobs[folder])
        work += int(segment["work"])
        n = len(observed)
        if n == 2:
            fork_start = work
        require(
            score == int(observed[-1]["end"]) == checkpoints[-1][0]
            and checkpoints[-1][2] == work,
            "wrong tail",
        )
    require(
        n == 8
        and floor <= score <= initial <= start
        and work == prefix + sum(components.values()),
        "incomplete branch",
    )
    require(
        start - score == admitted + sum(int(r["gain"]) for r in observed),
        "unpriced gain",
    )
    order = [r["kind"] for r in observed]
    if arm in EXPOSE:
        require(
            order[:4] == arm.replace("path", "paths").split("-") * 2,
            "different exposure menu",
        )
    path = [r for r in observed if r["kind"] == "paths"]
    result = {
        "case": case,
        "arm": arm,
        "actual": actual,
        "start": start,
        "arrival": initial,
        **decisions,
        "score2": int(observed[1]["end"]),
        "score4": int(observed[3]["end"]),
        "score6": int(observed[5]["end"]),
        "score": score,
        "gain": start - score,
        "admission_gain": admitted,
        "paths": len(path),
        "path_gain": sum(int(r["gain"]) for r in path),
        "paths4": order[:4].count("paths"),
        "order": ",".join(order),
        "floor": floor or "",
        "owned": int(bool(floor)),
        "recovered": int(bool(floor) and not s["floor"]),
        "lower_gain": floor - int(s["floor"]) if s["floor"] else 0,
        "prefix": prefix,
        "work": work,
        **components,
        "menu_cpu": cpu,
        "solve_cpu": solve,
        "check_cpu": replay,
        "funded": checkpoints[-1][3],
        "full": checkpoints[-1][4],
        **fork,
    }
    for cap in CAPS:
        for index, label in enumerate(("score", "funded", "full"), start=2):
            available = [p for p in checkpoints if p[index] <= cap * 1000000]
            price, jobs_done = available[-1][:2] if available else (start, 0)
            result[f"{label}{cap}"] = price
            result[f"{label}_jobs{cap}"] = jobs_done
    return result


def summarize(rows):
    by_arm = {arm: {r["case"]: r for r in rows if r["arm"] == arm} for arm in ARMS}
    totals = []
    for arm, group in by_arm.items():
        total = {"arm": arm, "n": len(group)}
        for k in next(iter(group.values())):
            r = next(iter(group.values()))
            if isinstance(r[k], (int, float)) and k not in (
                "fork4",
                "fork6",
                "fork_native",
            ):
                total[k] = sum(r[k] or 0 for r in group.values())
        total.update(
            {
                key: sum(r[key] for r in group.values() if key in r)
                for key in ("fork4", "fork6", "fork_native")
            }
        )
        total["floor_changes"] = sum(r["lower_gain"] > 0 for r in group.values())
        totals.append(total)
    differences = []
    reversals = []
    for baseline in (
        "ordinary",
        "path-first",
        "greedy",
        "direct",
        "refine",
        "pure-path",
    ):
        for arm in ARMS:
            if arm == baseline:
                continue
            left = by_arm[baseline]
            right = by_arm[arm]
            cases = sorted(set(left) & set(right))
            random = np.random.default_rng(SEED).integers(
                len(cases), size=(5000, len(cases))
            )
            for key in (
                "arrival",
                "score2",
                "score4",
                "score6",
                "score",
                *(
                    f"{label}{cap}"
                    for cap in CAPS
                    for label in ("score", "funded", "full")
                ),
            ):
                v = np.array([left[c][key] - right[c][key] for c in cases])
                lo, hi = np.percentile(v[random].sum(axis=1), [2.5, 97.5])
                differences.append(
                    {
                        "left": baseline,
                        "right": arm,
                        "key": key,
                        "n": len(v),
                        "wins": int(sum(v > 0)),
                        "ties": int(sum(v == 0)),
                        "losses": int(sum(v < 0)),
                        "difference": int(sum(v)),
                        "low": float(lo),
                        "high": float(hi),
                    }
                )
            for initial, final in (
                ("arrival", "score"),
                ("score4", "score"),
                ("score2", "fork6"),
                ("score4", "fork4"),
                ("score6", "fork6"),
            ):
                c = [k for k in cases if final in left[k] and final in right[k]]
                start = np.array([left[k][initial] - right[k][initial] for k in c])
                finish = np.array([left[k][final] - right[k][final] for k in c])
                reversals.append(
                    {
                        "left": baseline,
                        "right": arm,
                        "from": initial,
                        "to": final,
                        "n": len(c),
                        "lead_start": int(sum(start)),
                        "lead_end": int(sum(finish)),
                        "win_loss": int(sum((start > 0) & (finish < 0))),
                        "loss_win": int(sum((start < 0) & (finish > 0))),
                        "flat_win": int(sum((start == 0) & (finish > 0))),
                        "flat_loss": int(sum((start == 0) & (finish < 0))),
                        "loss_loss": int(sum((start < 0) & (finish < 0))),
                        "win_win": int(sum((start > 0) & (finish > 0))),
                    }
                )
    return totals, differences, reversals


def main(q, check):
    root = q / "panel"
    files, rows = load(q)
    for name, records in zip(
        ("results", "totals", "contrasts", "reversals"),
        (rows, *summarize(rows)),
        strict=True,
    ):
        target = root / (name + ".tsv")
        table(target, records, check=check or target.exists())
        files.append(target)
        print(name, len(records), digest(target), flush=True)
    seal(root / "audit.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), a.check)
