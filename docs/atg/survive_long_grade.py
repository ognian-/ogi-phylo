"""Audit the long controls and compare pinned, independently replayed trajectories.

The optional diagnosis uses 2B work only to measure unresolved first receipts.
These measurements never contribute endpoints to the trajectory.
"""

import argparse
import csv
from pathlib import Path

import frontier_natural as base
import survive_long as control
from survive_natural_grade import check_run

require = base.require


def write(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)


def check(folder, task, tag):
    r, replay = check_run(folder, task)
    run = folder / "run"
    entries = base.lines(run / "LEDGER.jsonl")
    proofs = {x["dir"]: x for x in replay["evidence"]}
    lo = hi = None
    prod = ver = 0
    history = []
    guided = 0
    attempts = []
    for e in entries:
        if e["event"] == "search":
            history.append((e["start_total"], e["total"], e["seed"]))
            guided += int(e["guided"])
        if e["event"] != "proof":
            continue
        name = e["dir"]
        prod += e["work"] + e["guide_work"]
        ver += e["verify_work"]
        require((prod, ver) == (e["fresh_proof_work"], e["fresh_verify_work"]), e)
        require(e["verified"] == (name in proofs), e)
        if e["verified"]:
            p = proofs[name]
            for file, key in [
                ("source.pb", "source_file_sha256"),
                ("witness.pb", "witness_file_sha256"),
                ("proof.txt", "proof_sha256"),
            ]:
                require(base.pin(run / name / file) == p[key], (folder, e))
            lower, upper = e["lower_bound"], e["upper_bound"]
            require((lower, upper) == (p["lower_bound"], p["upper_bound"]), e)
            lo = lower if lo is None else max(lo, lower)
            hi = upper if hi is None else min(hi, upper)
        else:
            require(e["lower_bound"] is None and e["upper_bound"] is None, e)
        attempts.append(
            {
                **tag,
                "dir": name,
                "reason": e["reason"],
                "method": e.get(
                    "discovery_method", "refresh" if e.get("refresh") else "ordinary"
                ),
                "status": e["stop"],
                "prod": e["work"],
                "guide": e["guide_work"],
                "verify": e["verify_work"],
                "L": e["lower_bound"],
                "U": e["upper_bound"],
                "gain_L": e["lower_gain"],
                "gain_U": e["upper_gain"],
            }
        )
    require(len(history) == base.ROUNDS, tag)
    require((lo, hi) == (r["lower_bound"], r["upper_bound"]), tag)
    require((prod, ver) == (r["fresh_proof_work"], r["fresh_verify_work"]), tag)
    require(prod <= base.TOTAL and ver <= base.VERIFY, tag)
    require(len(attempts) == r["attempts"], tag)
    result = {
        **tag,
        "status": r["status"],
        "L": lo,
        "U": hi,
        "checked": r["best_checked"]["TOTAL"],
        "gap": r["gap"],
        "production": prod,
        "replay": ver,
        "combined": prod + ver,
        "verified": len(proofs),
        "attempts": len(attempts),
        "guided": guided,
        "cpu_s": base.read(folder / "solve.json")["cpu_s"],
        "observations": r["observations_sha256"],
        "reference": r["reference_sha256"],
        "literal": r["best_checked"]["literal_sha256"],
        "source": r["grammar"]["source_sha256"],
    }
    return result, attempts, history


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--diagnose", action="store_true")
    parser.add_argument("--standalone", action="store_true")
    args = parser.parse_args()
    dest = args.dest.resolve()
    study = args.study.resolve()
    spec = base.read(dest / "PLAN.json")
    cpus = [spec["tasks"][key]["cpu"] for key in control.CASES[:2]]
    require(control.plan(study, dest, cpus) == spec, "changed plan, inputs or binary")
    old = base.read(study / "PLAN.json")
    spec["install"] = old["legacy"]
    rows = []
    events = []
    diagnostics = []
    for key in control.CASES:
        root = dest / "runs" / key
        long, attempts, history = check(
            root, spec["tasks"][key], {"panel": key, "arm": "long"}
        )
        rows.append(long)
        events.extend(attempts)
        first = attempts[0]
        if first["status"] == "verification_unresolved":
            d = base.diagnose(dest, spec, key, first, args.diagnose)
            diagnostics.append(
                {
                    "panel": key,
                    "arm": "long",
                    "dir": first["dir"],
                    "live_work": first["verify"],
                    "status": d["status"],
                    "work": int(d["work"]),
                    "L": int(d["lower_bound"]) if d["status"] == "verified" else None,
                    "U": int(d["upper_bound"]) if d["status"] == "verified" else None,
                }
            )
        if not args.standalone:
            for arm in ("refresh", "repeat", "discover"):
                job = key + "/" + arm
                r, attempts, h = check(
                    study / "runs" / job, old["tasks"][job], {"panel": key, "arm": arm}
                )
                require(
                    (r["observations"], r["reference"])
                    == (long["observations"], long["reference"]),
                    key,
                )
                r["same_final_source_as_long"] = r["source"] == long["source"]
                r["same_literal_as_long"] = r["literal"] == long["literal"]
                r["same_history_as_long"] = h == history
                rows.append(r)
                events.extend(attempts)
        long.update(
            same_final_source_as_long=True,
            same_literal_as_long=True,
            same_history_as_long=True,
        )
    name = "standalone" if args.standalone else "paired"
    write(dest / (name + ".tsv"), rows)
    write(dest / (name + "-proofs.tsv"), events)
    if diagnostics:
        write(dest / "diagnostics.tsv", diagnostics)
    for r in rows:
        print(
            *(
                r[k]
                for k in (
                    "panel",
                    "arm",
                    "status",
                    "L",
                    "U",
                    "checked",
                    "production",
                    "replay",
                    "same_history_as_long",
                )
            )
        )


if __name__ == "__main__":
    main()
