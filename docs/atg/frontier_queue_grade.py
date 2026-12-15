"""Audit every native interval, fit held-problem forecasts and score spend frontiers."""

import argparse
import csv
import io
import json
from pathlib import Path
from statistics import mean

from frontier_queue import (
    CAPS,
    CASES,
    MODES,
    PROTOCOL,
    VERIFY,
    M,
    digest,
    load,
    require,
    write,
)
from frontier_queue_model import frontiers, group, metrics, predict


def lines(path):
    return [json.loads(row) for row in path.read_bytes().splitlines()]


def emit(folder, name, rows):
    fields = list(dict.fromkeys(k for row in rows for k in row))
    text = io.StringIO()
    w = csv.DictWriter(text, fieldnames=fields, delimiter="\t", lineterminator="\n")
    w.writeheader()
    w.writerows(rows)
    path = folder / (name + ".tsv")
    if path.exists():
        require(path.read_text() == text.getvalue(), name)
    else:
        with path.open("x") as f:
            f.write(text.getvalue())


def fields(line):
    return dict(token.split("=", 1) for token in line.decode().split() if "=" in token)


def one(folder, spec, case, cap, mode, cohort):
    run = folder / "run"
    for phase in ("replay", "solve"):
        record = load(folder / (phase + ".json"))
        require(record["returncode"] in ((0, 3) if phase == "solve" else (0,)), folder)
        require(record["argv"][-len(spec[phase]) :] == spec[phase], folder)
    cmd = spec["solve"]
    require(cmd[cmd.index("--proof-work") + 1] == str(cap * M), folder)
    require(cmd[cmd.index("--verify-work") + 1] == str(VERIFY), folder)
    r = load(run / "RESULT.json")
    rp = load(folder / "replay.stdout")
    for key in [
        "grammar",
        "observations_sha256",
        "reference_sha256",
        "gap",
        "status",
        "globally_optimal",
        "lower_bound",
        "upper_bound",
    ]:
        require(r[key] == rp[key], (key, folder))
    require(
        rp["scope"] == "all_topologies"
        and rp["proofs"] in (0, 1)
        and r["attempts"] == 1
        and r["searches"] == 0
        and not r["pending"],
        folder,
    )
    require(r["settings"].get("proof_priority", "normal") == mode, folder)
    ledger = lines(run / "LEDGER.jsonl")
    (e,) = [z for z in ledger if z["event"] == "proof"]
    require(
        e["verified"] == bool(rp["proofs"])
        and e["lower_bound"] == rp["lower_bound"]
        and e["upper_bound"] == rp["upper_bound"],
        folder,
    )
    require(e["snapshot"] == rp["grammar"]["snapshot"] == "grammar-000001", folder)
    require(
        e["work"] <= cap * M and e["verify_work"] <= VERIFY and e["guide_work"] == 0,
        folder,
    )
    folder = run / e["dir"]
    proof = folder / "proof.txt"
    if e["verified"]:
        require(digest(proof) == rp["evidence"][0]["proof_sha256"], folder)
    else:
        verify = fields((folder / "verify.stdout").read_bytes().splitlines()[0])
        require(
            verify["status"] == "unresolved"
            and verify["stop"] == "work_limit"
            and e["verify_work"] == VERIFY,
            folder,
        )
        require(
            not rp["evidence"]
            and rp["lower_bound"] is None
            and rp["upper_bound"] is None,
            folder,
        )
    with proof.open("rb") as f:
        header = fields(f.readline())
        scopes = [
            fields(line) for line in f if line.startswith(b"topology_certify_reprice ")
        ]
    meta, *records = lines(folder / "grammar.jsonl")
    require(
        meta["authority"] == "advisory"
        and int(header["work"]) == meta["production_work"] == e["work"],
        folder,
    )
    require(
        meta["probe_work"] + meta["nomination_work"] + meta["cutoff_work"]
        == e["grammar_work"],
        folder,
    )
    probe = [
        (x["present_lower"], x["omitted_lower"])
        for x in records
        if x["event"] == "case" and x["channel"] == "probe"
    ]
    advisory = [x for x in records if x["event"] == "scope" and x["channel"] == "probe"]
    upper = advisory[0]["target"] + 1 if advisory else r["grammar"]["total"]
    active = [x for x in records if x["event"] == "scope" and x["channel"] == "receipt"]
    require(len(scopes) == len(active), folder)
    attempts = []
    for i, (a, b) in enumerate(zip(scopes, active, strict=True)):
        k = b["target"]
        require(
            int(a["ordinal"]) == b["attempt"] == i and int(a["target"]) == k < upper,
            folder,
        )
        require(
            int(a["cases"]) == b["cases"] and int(a["excluded"]) == b["excluded"],
            folder,
        )
        require(not b["excluded"] or (e["verified"] and rp["lower_bound"] > k), folder)
        attempts.append(
            {"target": k, "cases": b["cases"], "excluded": int(b["excluded"])}
        )
    return {
        "case": case,
        "cap": cap,
        "mode": mode,
        "cohort": cohort,
        "leaves": meta["leaves"],
        "sites": meta["sites"],
        "active": int(header["active_sites"]),
        "nodes": r["grammar"]["nodes"],
        "upper_at_commit": upper,
        "nominated": meta["nominated"],
        "probe_work": meta["probe_work"],
        "probe": probe,
        "attempts": attempts,
        "targets": len(attempts),
        "production": e["work"],
        "verify": e["verify_work"],
        "spend": e["work"] + e["verify_work"],
        "verified": e["verified"],
        "lower": rp["lower_bound"],
        "upper": rp["upper_bound"],
        "source": rp["grammar"]["source_sha256"],
        "witness": rp["grammar"]["witness_sha256"],
        "observation": rp["observations_sha256"],
        "receipt": digest(proof),
        "external_s": load(folder.parents[1] / "replay.json")["cpu_s"],
    }


def check_pin(out, source, pin):
    # The original pilot archived the exact capture and predictor before
    # formatting. Accept that snapshot when grading the original archive.
    path = Path(source)
    if path.exists() and digest(path) == pin:
        return
    saved = out / "frozen" / path.name
    require(
        path.name in ("frontier_queue.py", "frontier_queue_model.py")
        and saved.exists()
        and digest(saved) == pin,
        source,
    )


def capture(out, partial=False):
    plan = load(out / "PLAN.json")
    require(plan["protocol"] == PROTOCOL, "capture drift")
    archive = Path(plan["prior"])
    old = load(archive / "PLAN.json")
    for p, pin in {**old["pins"], **plan["pins"]}.items():
        check_pin(out, p, pin)
    jobs = []
    for case in old["cases"]:
        for cap in (100, 500):
            level = "tight" if cap == 100 else "large"
            for mode in MODES:
                key = f"{level}/{case}/{mode}"
                jobs.append(
                    one(archive / key, old["tasks"][key], case, cap, mode, "archived")
                )
    for case in CASES:
        for cap in CAPS:
            for mode in MODES:
                key = f"{case}/{cap}/{mode}"
                if partial and not (out / key / "replay.json").exists():
                    continue
                jobs.append(
                    one(out / key, plan["tasks"][key], case, cap, mode, "fresh")
                )
    for case, rows in group(jobs, "case").items():
        for key in ("source", "witness", "observation"):
            require(len({x[key] for x in rows}) == 1, (case, key))
        require(len({x["upper"] for x in rows if x["verified"]}) == 1, case)
    require(
        len(group(jobs, "observation")) == len(group(jobs, "case")),
        "observation overlap",
    )
    return jobs


def summaries(rows):
    out = []
    for cohort, observed in group(rows, "cohort").items():
        for model, cohort_rows in group(observed, "model").items():
            summary = {"cohort": cohort, "model": model, "problems": len(cohort_rows)}
            for field in ("receipts", "targets", "first_excluded", "excluded"):
                summary[field] = sum(x[field] for x in cohort_rows)
            for field in ("brier", "first_brier", "log_cost_error"):
                summary[field] = mean(x[field] for x in cohort_rows)
            out.append(summary)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--partial",
        action="store_true",
        help="Validate completed runs without examining forecasts",
    )
    args = parser.parse_args()
    out = args.out.resolve()
    for entry in (out / "FROZEN.sha256").read_text().splitlines():
        pin, name = entry.split()
        check_pin(out, Path(__file__).with_name(Path(name).name), pin)
    jobs = capture(out, args.partial)
    if args.partial:
        print(len(jobs), "audited jobs")
        return
    write(out / "features.json", jobs)
    events, queue = predict(jobs)
    bycase = metrics(events)
    scores = summaries(bycase)
    # Failures remain in the expenditure and prediction sample. No
    # unresolved receipt supplies an endpoint for any spend envelope.
    failed = {(j["case"], j["cap"]) for j in jobs if not j["verified"]}
    require(
        all(not j["verified"] for j in jobs if (j["case"], j["cap"]) in failed),
        "partial triplet",
    )
    decisions, points, areas = frontiers([j for j in jobs if j["verified"]], queue)
    emit(
        out,
        "runs",
        [{k: v for k, v in j.items() if k not in ("attempts", "probe")} for j in jobs],
    )
    emit(out, "forecasts", events)
    emit(out, "metrics", bycase)
    emit(out, "scores", scores)
    emit(out, "decisions", decisions)
    emit(out, "envelope", points)
    emit(out, "areas", areas)
    print(json.dumps(scores, indent=2))


if __name__ == "__main__":
    main()
