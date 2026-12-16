"""Reconcile the rejected transfer launch with the unchanged full retry.

The invalid allocation remains invalid even if the native witness agrees.
Do not pool the faster of two executions, replay their charges interchangeably,
or substitute a second charge into the original dispatch ledger.
"""

import argparse
from pathlib import Path

from frontier_actions import digest, ledger, read, require, table, write
from response_schedule import dispatch
from response_schedule_lock import BUDGET, EXTRA, tariff


def result(folder):
    run = folder / "run"
    output = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    process = read(folder / "check.json")
    require(
        process["returncode"] == 0
        and read(folder / "solve.json")["returncode"] in (0, 3),
        "unverified process",
    )
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = [e for e in events if e["event"] == "proof"]
    values = {
        "profile": output["profile_work"],
        "recovery": output["recovery_work"],
        "price": output["price_work"],
        "proof": sum(e["work"] + e["guide_work"] for e in proofs),
        "replay": sum(e["verify_work"] for e in proofs),
        **{
            k: commits[-1][f"{k}_work"]
            for k in ("chart", "membership", "producer", "publication", "trace")
        },
    }
    witness = digest(run / "witness.pb")
    require(witness == receipt["best_checked"]["file_sha256"], "bad witness")
    return {
        "work": sum(values.values()),
        "check_cpu": process["cpu_s"],
        "solver": read(folder / "solve.json")["argv"][7:],
        "inputs": [
            digest(f) for f in [run / "source.pb", *sorted(run.glob("donor-*.pb"))]
        ],
        "witness": witness,
        "trajectory": [c["total"] for c in commits],
        "receipts": [
            (x["verified"], x["lower_bound"], x["upper_bound"], x["stop"])
            for x in proofs
        ],
        "bracket": (receipt["lower_bound"], receipt["upper_bound"]),
        "meters": values,
    }


def audit(q, check):
    old = q / "schedule/triple-first"
    new = q / "schedule/triple"
    require(read(old / "start.json") == read(new / "start.json"), "different lock")
    require(read(new / "complete.json")["runs"] == 384, "incomplete retry")
    forecasts = {r["case"]: r for r in read(q / "schedule/forecast.json")}
    rows = []
    failures = []
    shifts = []
    for case in EXTRA:
        before = {}
        first = old / "actions/held/runs" / case
        for f in sorted(first.iterdir()):
            name = f.name
            a = result(f)
            b = result(new / "actions/held/runs" / case / name)
            before[name] = a
            require(
                a["solver"] == b["solver"] and a["inputs"] == b["inputs"],
                "changed trial",
            )
            rows.append(
                {
                    "case": case,
                    "name": name,
                    **{
                        k: int(a[k] == b[k])
                        for k in (
                            "witness",
                            "trajectory",
                            "receipts",
                            "bracket",
                            "meters",
                        )
                    },
                    "first_work": a["work"],
                    "retry_work": b["work"],
                    "first_cpu": round(1e9 * a["check_cpu"]),
                    "retry_cpu": round(1e9 * b["check_cpu"]),
                }
            )
            owner = read(old / "dispatch" / (case + "-" + name + ".json"))
            require(owner["budget"] in BUDGET, "unexpected completion")
            cap, guard = BUDGET[owner["budget"]]
            require(owner["before"] + guard <= cap, "unaffordable launch")
            cpu = tariff(rows[-1]["first_cpu"]) if owner["budget"] == "joint" else 0
            spent = owner["before"] + a["work"] + cpu
            if spent > cap:
                failures.append(
                    {
                        "case": case,
                        "name": name,
                        **owner,
                        "work": a["work"],
                        "cpu_charge": cpu,
                        "after": spent,
                        "overrun": spent - cap,
                    }
                )
        # The first logs refer to the original location. Read scores and
        # CPU from their own retained copies, with the original lock.
        requested = []

        def fetch(
            name, mode, policy, spent, case=case, before=before, requested=requested
        ):
            owner = read(old / "dispatch" / (case + "-" + name + ".json"))
            require(
                owner == {"budget": mode, "policy": policy, "before": spent},
                "request drift",
            )
            requested.append(name)
            return before[name]

        prior = old / "dispatch" / (case + ".json")
        try:
            events, offers = dispatch(forecasts[case], fetch)
        except ValueError as exc:
            require(
                str(exc) == "budget exceeded"
                and not prior.exists()
                and failures[-1]["case"] == case
                and failures[-1]["name"] == requested[-1],
                "unexpected failure",
            )
        else:
            require(
                read(prior) == {"events": events, "requests": list(offers)},
                "application drift",
            )
            repeat = read(new / "dispatch" / (case + ".json"))["events"]
            actions = lambda log: [
                (e["policy"], e["name"]) for e in log if e["budget"] == "joint"
            ]
            if actions(events) != actions(repeat):
                shifts.append(case)
        require(set(requested) == set(before), "missing or stray request")
    require(len(rows) == 285 and len(failures) == 2, "launch incomplete")
    dest = q / "audit"
    log = dest / "overlap.tsv"
    table(log, rows, check)
    doc = {
        "files": {
            f.name: digest(f)
            for f in (Path(__file__), new / "start.json", new / "complete.json", log)
        },
        "overlap": len(rows),
        "overruns": failures,
        "changed_joint_requests": shifts,
        "agree": {
            k: sum(r[k] for r in rows)
            for k in ("witness", "trajectory", "receipts", "bracket", "meters")
        },
        "cpu_gt_4s": {
            k: sum(r[k] > 4_000_000_000 for r in rows)
            for k in ("first_cpu", "retry_cpu")
        },
    }
    seal = dest / "retry.json"
    if check:
        require(read(seal) == doc, "changed overlap")
    else:
        write(seal, doc)
    print(doc)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    audit(args.archive.resolve(), args.check)
