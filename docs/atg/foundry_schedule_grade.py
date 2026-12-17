"""Audit the native feedback decisions and cost the paired restoration experiment."""

import argparse
import itertools
from pathlib import Path

import numpy as np
from construct_panel_donors import seal
from foundry_schedule import ARMS, HISTORY, SEED, sources
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import replay
from realize_actions import SESSION
from response_work import intake
from survive_predict import read_rows


def trace(run, events, arm, step):
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    require(len(commits) == 3 and len(searches) == 2, "incomplete epoch")
    settings = ARMS["early5" if step else arm]
    path, limit = settings
    active = path == "adaptive"
    gain = streak = 0
    history = []
    position = None
    generation = None
    offset = 0
    for i, (start, end, action) in enumerate(
        zip(commits[:-1], commits[1:], searches, strict=True)
    ):
        require(
            action["seed"] == SEED + step // 2 + i
            and action["dir"] == end["snapshot"]
            and action["exact"]
            and not action["guided"]
            and action["start_total"] == start["total"]
            and action["total"] == end["total"]
            and end["jobs"] == 2 * i + 2,
            "invalid search",
        )
        rows = [
            e for e in ledger(run / end["snapshot"]) if e["event"] == "enrichment-job"
        ]
        require(
            len(rows) == 2
            and sum(j["work"] for j in rows)
            == end["producer_work"] - start["producer_work"]
            and rows[0]["input_TOTAL"] == start["total"],
            "wrong batch",
        )
        for j, r in enumerate(rows):
            if position is None or (not j and generation != r["generation"]):
                position = (
                    int(not (streak == 0 or (streak == 1 and gain >= 2)))
                    if active
                    else int(path)
                )
                ceiling = limit // 5 if active and gain >= 2 else limit
                prior = gain
                offset = 0
                generation = r["generation"]
            if active:
                require(
                    (r["path_position"], r["path_ceiling"], r["previous_path_gain"])
                    == (position, ceiling, prior),
                    "path response",
                )
            is_path = r["kind"] == "paths"
            require(is_path == (offset == position), "producer order")
            if is_path:
                require(
                    r["work"] <= ceiling and (not active or r["allowance"] == ceiling),
                    "path charge",
                )
            value = end["total"] if j else rows[1]["input_TOTAL"]
            delta = r["input_TOTAL"] - value
            require(delta >= 0, "lost incumbent")
            history.append(
                {
                    "job": step + len(history) + 1,
                    "kind": r["kind"],
                    "score": value,
                    "gain": delta,
                    "position": position,
                    "ceiling": ceiling,
                    "work": r["work"],
                    "offers": r["offers"],
                    "stop": r["stop"],
                    "generation": r["generation"],
                }
            )
            offset += 1
            if is_path:
                streak += 1
                gain = delta
            else:
                streak = 0
            if delta:
                position = None
    return history


def account(run, events, commits, result):
    charges = {}
    imported = (
        sum(
            (run / "import" / name).stat().st_size
            for name in ("source.pb", "witness.pb", "trace.jsonl", "COMMIT.txt")
        )
        if (run / "import").exists()
        else 0
    )
    external = imported
    for e in events:
        if e["event"] == "profile":
            external += e["work"]
        if e["event"] == "commit":
            external += sum(
                (run / e["snapshot"] / f).stat().st_size
                for f in ("source.pb", "witness.pb", "trace.jsonl")
            )
            snapshot = e["snapshot"]
            charges[snapshot] = external + sum(e[k] for k in SESSION)
        if e["event"] == "proof":
            external += e["work"] + e["verify_work"]
            charges[snapshot] += e["work"] + e["verify_work"]
    require(
        result["profile_work"] == intake(run, events, commits) + imported
        and external
        == result["profile_work"]
        + result["fresh_proof_work"]
        + result["fresh_verify_work"]
        and not any(
            result[k]
            for k in ("price_work", "request_work", "conditional_work", "recovery_work")
        ),
        "unaccounted expense",
    )
    return [charges[c["snapshot"]] for c in commits]


def arm_result(folder, key, src, owner, arm, check):
    rows, stages = [], []
    spent = 0
    prior = None
    cpu = validation = 0.0
    for step in (0, 4):
        base = folder / key / arm / str(step)
        run = base / "run"
        rec = read(base / "check.stdout")
        item = check[key, arm, step]
        require(
            item["sha256"] == digest(base / "check.stdout")
            and int(item["code"]) in (0, 3),
            "replay",
        )
        cpu += float(item["cpu_s"])
        validation += float(item["replay_cpu_s"])
        events = ledger(run)
        commits = [e for e in events if e["event"] == "commit"]
        result = read(run / "RESULT.json")
        replay(run, events, commits, result, rec)
        require(
            rec["source_file_sha256"] == digest(src) == digest(run / "source.pb")
            and rec["observations_sha256"] == owner["alignment"]
            and rec["reference_sha256"] == owner["reference"]
            and rec["best_checked"]["TOTAL"] == commits[-1]["total"],
            "basis or endpoint",
        )
        if prior:
            (restored,) = [r for r in events if r["event"] == "restore"]
            require(
                restored["commit_sha256"] == prior["commit_sha256"]
                and prior["total"] == commits[0]["total"],
                "unmatched handoff",
            )
        costs = account(run, events, commits, result)
        batch = trace(run, events, arm, step)
        rows.extend({"case": key, "arm": arm, **r} for r in batch)
        for c, cost in zip(commits, costs, strict=True):
            stages.append(
                {
                    "case": key,
                    "arm": arm,
                    "step": step,
                    "job": step + c["jobs"],
                    "total": c["total"],
                    "cost": spent + cost,
                    "nodes": c["nodes"],
                    "edges": c["edges"],
                }
            )
        prior = commits[-1]
        spent += costs[-1]
    require(
        all(
            a["total"] >= b["total"] and a["cost"] <= b["cost"]
            for a, b in itertools.pairwise(stages)
        ),
        "clock",
    )
    opening = stages[0]["total"]
    out = {
        "case": key,
        "arm": arm,
        "start": opening,
        "total_work": spent,
        "cpu_s": round(cpu, 5),
        "external_s": round(validation, 5),
        "visits": sum(r["kind"] == "paths" for r in rows[:4]),
        "first4_path_gain": sum(r["gain"] for r in rows[:4] if r["kind"] == "paths"),
        **{"job" + str(r["job"]): r["total"] for r in stages},
    }
    for m in (16, 32, 64, 128, 256, 512, 1024, 2048):
        cap = m * 1000000
        out[f"save{m}"] = max(
            [0] + [opening - r["total"] for r in stages if r["cost"] <= cap]
        )
        out[f"area{m}"] = (
            sum(
                (a["total"] - b["total"]) * max(0, cap - b["cost"])
                for a, b in itertools.pairwise(stages)
            )
            / cap
        )
    need = (
        20 if "upper" not in owner else max(1, (opening - int(owner["upper"]) + 3) // 4)
    )
    out.update(
        need=need,
        hit=next((r["cost"] for r in stages if opening - r["total"] >= need), 0),
        saved4=opening - out["job4"],
        saved8=opening - out["job8"],
    )
    return out, rows, stages


def main(u, group, check):
    src = sources(u, group)
    base = u / "schedule" / group
    if group == "history":
        specs = {
            r["case"]: {
                **r,
                "alignment": r["observations_sha256"],
                "reference": r["reference_sha256"],
            }
            for r in read_rows(HISTORY)
        }
    else:
        specs = {r["case"]: r for r in read_rows(u / "panel/roster.tsv")}
    calls = {
        (r["case"], r["arm"], int(r["step"])): r for r in read_rows(base / "calls.tsv")
    }
    require(len(calls) == len(src) * len(ARMS) * 2, "missing calls")
    reports, jobs, stages = [], [], []
    for name in src:
        scores = []
        for arm in ARMS:
            report, entries, trajectory = arm_result(
                base, name, src[name], specs[name], arm, calls
            )
            reports.append(report)
            scores.append(report["start"])
            jobs.extend(entries)
            stages.extend(trajectory)
        require(len(set(scores)) == 1, "different initial prices")
    metrics = [
        "saved4",
        "saved8",
        "save64",
        "area64",
        "save256",
        "area256",
        "save1024",
        "area1024",
        "visits",
        "total_work",
        "cpu_s",
        "external_s",
    ]
    sums = []
    rng = np.random.default_rng(7719320)
    z = rng.integers(len(src), size=(5000, len(src)))
    for arm in ARMS:
        allr = [r for r in reports if r["arm"] == arm]
        hits = [r["hit"] for r in allr if r["hit"]]
        summary = {
            "arm": arm,
            "n": len(allr),
            "hits": len(hits),
            "median_if_hit": np.median(hits) if hits else "",
        }
        for m in metrics:
            x = np.array([r[m] for r in allr])
            y = np.array([r[m] for r in reports if r["arm"] == "early5"])
            d = x - y
            summary[m] = round(float(x.sum()), 4)
            if m in ("saved4", "saved8", "save64", "area64"):
                summary[m + "_wtl"] = "/".join(
                    map(str, [(d > 0).sum(), (d == 0).sum(), (d < 0).sum()])
                )
                if group == "fresh":
                    lo, hi = np.percentile(d[z].sum(axis=1), [2.5, 97.5])
                    summary[m + "_interval"] = f"{lo:.2f},{hi:.2f}"
        print(group, arm, summary, flush=True)
        sums.append(summary)
    outputs = []
    for name, rows in [
        ("cases", reports),
        ("jobs", jobs),
        ("stages", stages),
        ("totals", sums),
    ]:
        path = base / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        outputs.append(path)
    seal(
        base / "grade.json",
        [Path(__file__), base / "inputs.json", base / "calls.tsv", *outputs],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for group in ("history", "fresh"):
        main(args.archive.resolve(), group, args.check)
