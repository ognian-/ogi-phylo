"""Pair autonomous trajectories by instance and random stream at common budgets."""

import argparse
from collections import defaultdict
from pathlib import Path
from statistics import mean

import geo_panel as ep
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from memory_spectral import LARGE, SMALL, seal, settings
from memory_spectral_native import ARMS as NATIVE


def audit(root, case, seed, arm, ref, pins):
    base = root / case
    first = read(base / "prefix.json")
    d = base / str(seed) / arm
    pins[str(base / "prefix.json")] = digest(base / "prefix.json")
    for f in (
        "trajectory.json",
        "cost.json",
        "replay_time.json",
        "replay.json",
        "mass.f64",
        "x.f64",
        "points.npy",
    ):
        pins[str(d / f)] = digest(d / f)
    receipt = read(d / "replay.json")
    require(
        receipt["prior"] == ref["lower_proof_sha256"]
        and int(ref["lower"]) == receipt["baseline"],
        "record",
    )
    require(
        receipt["trajectory"] == digest(d / "trajectory.json")
        and receipt["mass"] == digest(d / "mass.f64"),
        "weights",
    )
    for key in ("prior", "receipt"):
        p = root / "receipts" / case / receipt[key]
        report = read(p / "checked.json")["receipt"]
        require(
            report["observations_sha256"] == ref["observations_sha256"]
            and report["reference_sha256"] == ref["reference_sha256"]
            and digest(p / "proof.txt") == report["proof_sha256"] == receipt[key]
            and report["scope"] == "all_topologies"
            and report["lower"] == receipt["baseline" if key == "prior" else "lower"],
            "provenance",
        )
        pins[str(p / "checked.json")] = digest(p / "checked.json")
    times = read(d / "cost.json")
    publication = read(d / "replay_time.json")
    paper = read(d / "trajectory.json")
    cfg = settings(case)
    require((case, seed, arm) == (paper["case"], paper["seed"], paper["arm"]), "owner")
    budget = cfg["query"] or (first["anchors"] + 3) // 4
    records = paper["records"]
    require(len(records) == cfg["warm"] + cfg["steps"], "turns")
    seen = set()
    stages = []
    fixed = first["cpu"]
    queries = pivots = work = 0
    for t, (r, cost) in enumerate(zip(records, times["rounds"], strict=True)):
        file = d / f"pick-{t:02}.json"
        pins[str(file)] = digest(file)
        pick = read(file)
        require(
            pick["t"] == t == r["t"] and abs(pick["value"] - r["initial"]) < 1e-8,
            "blind forecast",
        )
        require(
            r["queries"] == (len(paper["anchors"]) if t < cfg["warm"] else budget)
            and len(set(pick["actions"])) == len(pick["actions"]) == r["queries"],
            "quota",
        )
        require(
            r["value"] >= r["initial"] - 1e-6
            and r["tip_work"] == sum(p[2] for p in r["paths"]),
            "steps",
        )
        queries += r["queries"]
        work += r["tip_work"]
        pivots += r["pivots"]
        require(work == r["work"], "accounting")
        for support, b, origin in r["outcomes"]:
            key = tuple(support)
            require(key not in seen and b > 0 and origin, "ancestry")
            seen.add(key)
        require(r["pool"] == len(seen), "bank size")
        stages.append(
            {
                "case": case,
                "seed": seed,
                "arm": arm,
                "t": t,
                "lp": r["value"],
                "change": r["value"] - r["initial"],
                "dual": r["dual"],
                "primal": r["primal"],
                "exact": int(bool(r["dual"]) and r["dual"] == r["primal"]),
                "offered": r["attempts"],
                "new": r["new"],
                "bank": r["pool"],
                "positive": r["positive"],
                "supported": r["supported"],
                "queries": queries,
                "tip_work": work,
                "pivots": pivots,
                "decide_s": cost[0],
                "grow_s": cost[1],
                "fit_s": cost[2],
                "cpu": fixed + cost[3],
                "wall": cost[4],
            }
        )
    row = {
        "case": case,
        "seed": seed,
        "arm": arm,
        "initial": first["initial"],
        "lp": records[-1]["value"],
        "gain": records[-1]["value"] - first["initial"],
        "average": mean(r["value"] for r in records[cfg["warm"] :]),
        "queries": queries,
        "tip_work": work,
        "pivots": pivots,
        "generated": len(seen),
        "positive": records[-1]["supported"],
        "peak_kib": times["peak_kib"],
        "discovery_cpu": times["cpu"] + fixed,
        "discovery_wall": times["wall"],
        "publish_cpu": publication["build"] + publication["cpu"],
        "total_cpu": times["cpu"] + fixed + publication["build"] + publication["cpu"],
        "register": receipt["baseline"],
        "rounded": receipt["rounded"],
        "charge": receipt["charge"],
        "lower": receipt["lower"],
        "retained": receipt["reported"],
        "replay_work": receipt["verify_work"],
        "replay_peak": receipt["verify_peak"],
        "attached": receipt["attached"],
        "receipt": receipt["receipt"],
    }
    return row, stages


def pair(reports, stages):
    lookup = {r["arm"]: r for r in reports}
    require(len({r["queries"] for r in reports}) == 1, "query mismatch")
    caps = {
        k: min(r[k] for r in reports)
        for k in ("tip_work", "discovery_cpu", "total_cpu")
    }
    for row in reports:
        part = stages[row["arm"]]
        for k in ("tip_work", "discovery_cpu"):
            key = "cpu" if k == "discovery_cpu" else k
            eligible = [r for r in part if r[key] <= caps[k]]
            row["matched_" + k] = eligible[-1]["lp"] if eligible else row["initial"]
            row["turns_" + k] = len(eligible)
        # Completion is measured conservatively at the final replay.
        row["matched_retained"] = (
            row["retained"]
            if row["total_cpu"] <= caps["total_cpu"]
            else row["register"]
        )
        for k, v in caps.items():
            row["limit_" + k] = v
        for arm in ("history", "direct"):
            row["vs_" + arm] = row["lp"] - lookup[arm]["lp"]
            row["early_vs_" + arm] = row["average"] - lookup[arm]["average"]
            row["matched_vs_" + arm] = row["matched_discovery_cpu"] - max(
                [
                    lookup[arm]["initial"],
                    *[
                        r["lp"]
                        for r in stages[arm]
                        if r["cpu"] <= caps["discovery_cpu"]
                    ],
                ]
            )


def summarize(reports):
    keys = (
        "lp",
        "gain",
        "average",
        "positive",
        "generated",
        "matched_tip_work",
        "matched_discovery_cpu",
        "discovery_cpu",
        "publish_cpu",
        "total_cpu",
        "queries",
        "tip_work",
        "pivots",
        "vs_history",
        "vs_direct",
        "early_vs_history",
        "matched_vs_history",
        "replay_work",
        "peak_kib",
    )
    grouped = defaultdict(list)
    for r in reports:
        grouped[r["case"], r["arm"]].append(r)
    for (case, arm), rows in grouped.items():
        yield {
            "case": case,
            "arm": arm,
            "replicates": len(rows),
            **{k: round(mean(r[k] for r in rows), 8) for k in keys},
            "register": rows[0]["register"],
            "verified_min": min(r["lower"] for r in rows),
            "verified_max": max(r["lower"] for r in rows),
            "wins": sum(r["vs_history"] > 1e-6 for r in rows),
            "losses": sum(r["vs_history"] < -1e-6 for r in rows),
            "ceiling_max": max(r["rounded"] for r in rows),
        }


def native(m, pins):
    h = m / "spectral/native"
    for case in ("d6", "d10"):
        baseline = m / "growth/main" / case
        first = dict(
            x.split("=") for x in (baseline / "stdout").read_text().split()[1:]
        )
        for arm in NATIVE:
            folder = h / case / arm
            path = folder / "verified.json"
            pins[str(path)] = digest(path)
            record = read(path)
            result = record["outputs"]
            require(
                result["growth_scans"] == 24
                and record["command"]["command"]
                == read(baseline / "command.json")["command"],
                "native comparison",
            )
            if result["published"]:
                require(
                    record["receipt"]["proof_sha256"] == digest(folder / "proof.txt")
                    and result["lower"] == record["receipt"]["lower"],
                    "native publication",
                )
            initial = int(first["pack_n"]) / int(first["pack_d"])
            final = result["pack_n"] / result["pack_d"]
            yield {
                "case": case,
                "arm": arm,
                "prefix": record["command"]["pool"],
                "baseline": initial,
                "charge": final,
                "delta": final - initial,
                "lower": result["lower"],
                "prior": result["prior"],
                "control": int(first["lower"]),
                "pivots": result["pivots"],
                "native_work": result["work"],
                "control_work": int(first["work"]),
                "cpu": record["prior"]["cpu"],
                "wall": record["prior"]["wall"],
            }


def main(m, check, partial):
    root = m / "spectral"
    require((root / "plan.json").read_bytes() == seal(m), "changed plan")
    ledger = extract(Path(__file__).with_name("reach_intervals.tsv"), ("case",))
    reports = []
    stages = []
    pins = {
        str(f): digest(f)
        for f in [
            root / "plan.json",
            Path(__file__),
            Path(__file__).with_name("memory_spectral_replay.py"),
        ]
    }
    for case in (*SMALL, *LARGE):
        cfg = settings(case)
        for seed in cfg["seeds"]:
            if partial and any(
                not (root / case / str(seed) / a / "replay.json").exists()
                for a in cfg["arms"]
            ):
                continue
            chunk = []
            seq = {}
            for arm in cfg["arms"]:
                row, part = audit(root, case, seed, arm, ledger[case,], pins)
                chunk.append(row)
                seq[arm] = part
                stages.extend(part)
            pair(chunk, seq)
            reports.extend(chunk)
    summary = list(summarize(reports))
    text = ep.tsv(summary)
    print(text.decode(), flush=True)
    if partial:
        return
    files = {
        "reports.tsv": ep.tsv(reports),
        "stages.tsv": ep.tsv(stages),
        "summary.tsv": text,
        "native.tsv": ep.tsv(list(native(m, pins))),
    }
    files["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in files.items()}}
    )
    ep.publish(root / "grade", files, check)
    print(ep.sha(files["check.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--partial", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check, args.partial)
