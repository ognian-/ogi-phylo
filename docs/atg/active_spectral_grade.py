"""Audit forecast locks and pair action, budget, intervention and proof results."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path
from statistics import mean

import geo_panel as ep
import numpy as np
from active_spectral import BATCH, NCORE, SEEDS, STEPS, TEST, TRAIN, M
from active_spectral_run import ARMS, choose, freeze, predict, train
from frontier_actions import digest, read, require


def path(root, case, seed, arm, weights, pins, partial):
    d = root / "spectral"
    src = d / "test" / case / str(seed) / arm
    initial = read(src.parent.parent / "start.json")
    record = read(src / "result.json")
    times = read(src / "timing.json")
    require(
        (case, seed, arm) == (record["case"], record["seed"], record["arm"]),
        "wrong owner",
    )
    for p in (
        src.parent.parent / "start.json",
        src / "result.json",
        src / "timing.json",
        src / "mass.f64",
    ):
        pins[str(p)] = digest(p)
    v = initial["value"]
    starts = {}
    paid = set()
    seen = Counter()
    stages = []
    total = 0
    q = 0
    for t, (r, clock) in enumerate(
        zip(record["records"], times["stages"], strict=True)
    ):
        file = src / f"pick-{t}.json"
        p = read(file)
        pins[str(file)] = digest(file)
        require(
            abs(r["prior"] - v) < 1e-6
            and abs(p["value"] - v) < 1e-6
            and r["value"] >= v - 1e-6,
            "previous",
        )
        require(
            r["selected"]
            == len(set(p["actions"]))
            == len(p["actions"])
            == min(BATCH, len(p["keys"])),
            "slots",
        )
        if p["keys"]:
            X = np.asarray(p["X"])
            pred = predict(weights, X, arm, seed, t)
            require(
                np.allclose(pred, p["forecast"], rtol=0, atol=1e-9)
                and choose(pred, p["meta"], seed, t, arm, seen) == p["actions"],
                "forecast",
            )
        for i in p["actions"]:
            k = tuple(p["keys"][i])
            require(
                k not in starts and p["meta"][i][1] not in k and p["meta"][i][2] in k,
                "wrong support",
            )
            starts[k] = p["meta"][i][0]
            seen[p["meta"][i][2]] += 1
        w = np.array(r["weights"])
        require(len(w) == len(starts) and len(seen) == r["incoming"], "prices")
        q += r["counts"][1]
        total += r["selected"]
        paid.update(np.flatnonzero(w > 1e-8))
        new = np.sum(w[total - r["selected"] :] > 1e-8)
        require(new == r["new"], "price")
        stages.append(
            {
                "case": case,
                "seed": seed,
                "arm": arm,
                "t": t,
                "lp": r["value"],
                "gain": r["value"] - v,
                "value": r["price"],
                "candidates": r["offered"],
                "added": r["selected"],
                "used": int(new),
                "total": total,
                "queries": q,
                "pivots": r["pivots"],
                "face": r["face_pivots"],
                "cpu": initial["cpu"] + clock["cpu"],
                "scan": clock["scan"],
                "pricing": clock["adverse"],
                "decide": clock["decide"],
                "refit": clock["refit"],
            }
        )
        v = r["value"]
    require(
        len(stages) == STEPS
        and [[list(k), b] for k, b in starts.items()] == record["added"],
        "union",
    )
    w = np.fromfile(src / "mass.f64", dtype="<f8")[-total:]
    require(
        np.max(np.abs(w - np.array(record["records"][-1]["weights"]))) < 1e-12,
        "weights",
    )
    born = set()
    for rec, s in zip(record["records"], stages, strict=True):
        born.update(
            i
            for i in range(s["total"] - s["added"], s["total"])
            if rec["weights"][i] > 1e-8
        )
    used = set(np.flatnonzero(w > 1e-8))
    train_cpu = sum(
        float((d / "train" / c / "cpu").read_text()) for c in TRAIN if c != case
    )
    row = {
        "case": case,
        "seed": seed,
        "arm": arm,
        "initial": initial["value"],
        "lp": v,
        "gain": v - initial["value"],
        "mean": mean(r["lp"] for r in stages),
        "queries": q,
        "cores": NCORE * STEPS,
        "selected": total,
        "miss": sum(r["added"] < BATCH for r in stages),
        "empty": sum(r["added"] == 0 for r in stages),
        "unique_in": len(seen),
        "born": len(born),
        "ever": len(paid),
        "used": len(used),
        "late": len(used - born),
        "pivots": sum(s["pivots"] for s in stages),
        "face_pivots": sum(s["face"] for s in stages),
        "scan": sum(s["scan"] for s in stages),
        "pricing": sum(s["pricing"] for s in stages),
        "refit": sum(s["refit"] for s in stages),
        "cpu": initial["cpu"] + times["cpu"],
        "wall": times["wall"],
        "peak_kib": times["peak"],
        "training": 0.0 if arm in ("rule", "random", "paid", "adverse") else train_cpu,
    }
    if partial:
        return row, stages
    base = d / "replay" / case / str(seed) / arm
    receipt = read(base / "receipt.json")
    cpu = read(base / "cpu.json")
    plan = read(base / "plan.json")
    require(
        receipt["proof"] == digest(base / "proof.txt")
        and receipt["verified"] == digest(base / "verified.txt")
        and plan["result"] == pins[str(src / "result.json")]
        and plan["mass"] == pins[str(src / "mass.f64")]
        and plan["bank"] == digest(base / "input.bank")
        and plan["binary"] == digest(root.parent / M / "release/install/bin/larch3"),
        "proof",
    )
    require(
        receipt["LP"] == v
        and receipt["lower"] == (receipt["n"] + receipt["d"] - 1) // receipt["d"],
        "endpoint",
    )
    for f in (
        "plan.json",
        "receipt.json",
        "cpu.json",
        "proof.txt",
        "verified.txt",
        "stdout",
        "refit.bank",
    ):
        pins[str(base / f)] = digest(base / f)
    row.update(
        lower=receipt["lower"],
        charge=receipt["charge"],
        n=receipt["n"],
        d=receipt["d"],
        slip=receipt["slip"],
        work=receipt["work"],
        replay=receipt["replay"],
        native_peak=receipt["peak"],
        native_cpu=cpu["total"],
        publish_cpu=cpu["fit"],
        verify_cpu=cpu["verify"],
        full_cpu=row["cpu"] + cpu["total"],
        proof=receipt["proof"],
    )
    return row, stages


def pair(reports, stages, partial):
    require(len({r["queries"] for r in reports}) == 1, "probe budget")
    lookup = {r["arm"]: r for r in reports}
    cap = min(r["cpu"] for r in reports)
    slots = min(r["selected"] for r in reports)
    if not partial:
        full = min(r["full_cpu"] for r in reports)
    for r in reports:
        seq = stages[r["arm"]]
        for key, cost, limit in (("matched", "cpu", cap), ("slots", "total", slots)):
            use = [z for z in seq if z[cost] <= limit]
            r[key] = use[-1]["lp"] if use else r["initial"]
            r[key + "_limit"] = limit
            r[key + "_steps"] = len(use)
        if not partial:
            r["full_limit"] = full
            r["matched_proof"] = (
                r["lower"]
                if r["full_cpu"] <= full
                else (852 if r["case"] == "d6" else 606)
            )
    for r in reports:
        for a in ("direct", "rule", "no_face"):
            for k in ("lp", "matched", "mean"):
                r[k + "_vs_" + a] = r[k] - lookup[a][k]


def held(root, case, seed, pins):
    path = root / "spectral/hold" / case
    p = path / f"probes-{seed}.json"
    g = path / f"grade-{seed}.json"
    pins.update({str(f): digest(f) for f in (p, g)})
    test, labels = read(p), read(g)
    random = np.random.default_rng(seed + 944).permutation(len(test["probes"]))
    for arm, pred in test["forecast"].items():
        v = np.asarray(pred)
        ids = random[np.argsort(-v[random], kind="stable")]
        row = {"case": case, "seed": seed, "arm": arm}
        for target in ("immediate", "delayed"):
            a = np.array(labels[target])
            y = a[:, 0]
            keep = ids[:6]
            row[target] = float(y[keep].sum())
            row[target + "_total"] = float(y.sum())
            row[target + "_hit"] = int(np.sum(y[keep] > 1e-7))
            row[target + "_paid"] = float(np.sum(a[keep, 1]))
            row[target + "_all"] = int(np.sum(y > 1e-7))
        yield row


def main(root, check, partial):
    require((root / "spectral/freeze.json").read_bytes() == freeze(root), "design")
    pins = {
        str(p): digest(p)
        for p in [
            Path(__file__),
            Path(__file__).with_name("active_spectral_replay.py"),
            root / "spectral/freeze.json",
            root / "spectral/amendment.json",
        ]
    }
    amend = read(root / "spectral/amendment.json")
    require(
        amend["previous"] == digest(root / "spectral/freeze.json")
        and amend["controller"]
        == digest(Path(__file__).with_name("active_spectral_resume.py")),
        "amendment",
    )
    for p in (root / "spectral/d6-paid-early").glob("pick*.json"):
        require(
            digest(p) == digest(root / "spectral/test/d6/642079/paid" / p.name),
            "retry drift",
        )
        pins[str(p)] = digest(p)
    grouped = defaultdict(list)
    cases = []
    stages = []
    scores = []
    for case in TEST:
        forecaster = train(root, case)
        for seed in SEEDS:
            if partial and any(
                not (
                    root / "spectral/test" / case / str(seed) / a / "timing.json"
                ).exists()
                for a in ARMS
            ):
                continue
            chunk = []
            seq = {}
            for arm in ARMS:
                row, part = path(root, case, seed, arm, forecaster, pins, partial)
                grouped[case, arm].append(row)
                chunk.append(row)
                stages.extend(part)
                seq[arm] = part
            pair(chunk, seq, partial)
            cases.extend(chunk)
            if not partial:
                scores.extend(held(root, case, seed, pins))
    summary = []
    for (case, arm), group in grouped.items():
        fields = [
            "lp",
            "mean",
            "matched",
            "slots",
            "cpu",
            "pricing",
            "refit",
            "selected",
            "born",
            "used",
            "late",
            "lp_vs_direct",
            "lp_vs_rule",
            "matched_vs_direct",
            "matched_vs_rule",
        ]
        if not partial:
            fields += ["native_cpu", "full_cpu", "lower", "work", "replay"]
        summary.append(
            {
                "case": case,
                "arm": arm,
                "reps": len(group),
                **{f: round(mean(r[f] for r in group), 7) for f in fields},
                "win_direct": sum(r["lp_vs_direct"] > 1e-6 for r in group),
                "win_rule": sum(r["lp_vs_rule"] > 1e-6 for r in group),
            }
        )
    if summary:
        print(ep.tsv(summary).decode())
    if partial:
        return
    files = {
        "reports.tsv": ep.tsv(cases),
        "stages.tsv": ep.tsv(stages),
        "hold.tsv": ep.tsv(scores),
        "summary.tsv": ep.tsv(summary),
    }
    files["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in files.items()}}
    )
    ep.publish(root / "spectral/grade", files, check)
    print(ep.sha(files["check.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--partial", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check, args.partial)
