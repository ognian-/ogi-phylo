"""Frozen fresh compact proof trial on 400 forced trajectories.

Run the paired compact solver and the untouched ordinary verifier independently.
The small-first retry is a separate policy on the ordinary paid logs.
"""

import argparse
from pathlib import Path
from time import monotonic

from alternatives_rights import read_rows
from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, ledger, read, require
from futures_hold_retry import CAP, RESERVE, fields, prefix, retry, verify_candidate
from reversals_panel_live import argv
from stitches_rights import collection, owner, save

ORDER = ("tbr24", "0100", "0111", "0101", "0110")
PRIOR = "atg-futures.nXwQj86H"
SIZES = (3000000, 128000, 256000)
LOCK = (
    "78fc58d26ec472a722866a2954c54630c7d8182089ddf2b31e52130c2c713976",
    "35b6baa89a8e5c70f7e4206d1d11fb9b4dafb29ea98b20bd9b1d8480351fe799",
)


def check_plan(q):
    files = []
    for name, pin in zip(("plan", "design"), LOCK, strict=True):
        f = q / (name + ".json")
        master = Path(__file__).with_name("reversals_retry_" + name + ".json")
        require(digest(master) == pin, "changed design")
        if not f.exists():
            f.write_bytes(master.read_bytes())
        require(digest(f) == pin, "prior decision drift")
        files.extend((master.resolve(), f))
    return files


def key(r):
    return (*owner(r), r["policy"])


def schedule(root):
    path = root / "panel/schedule.tsv"
    rows = read_rows(path)
    expected = {
        (g, f"test-{i:03d}", m)
        for g, n in (("base", 64), ("multi", 16))
        for i in range(n)
        for m in ORDER
    }
    require(len(rows) == 400 and set(map(key, rows)) == expected, "missing trajectory")
    for row in rows:
        require(
            int(row["cap"])
            == CAP
            == int(row["spent"]) + int(row["remaining"]) + RESERVE
            and int(row["reserve"]) == RESERVE,
            "allocation mismatch",
        )
    return sorted(rows, key=lambda r: (ORDER.index(r["policy"]), *owner(r)))


def location(root, mode, r):
    g, c, p = key(r)
    if mode == "regular":
        return root / "panel/live" / g / c / p
    return root / "retry" / mode / g / c / p


def lock(root, check):
    q = root / "retry"
    q.mkdir(exist_ok=True, parents=True)
    inputs = check_plan(q)
    schedule(root)
    h = root / "panel"
    files = [
        *inputs,
        Path(__file__).resolve(),
        h / "schedule.tsv",
        h / "launch.json",
        root.parent / PRIOR / "release/final/bin/larch3",
    ]
    files.extend(
        h / "rights" / (label + ".tsv") for label in ("opening", "tbr", "label")
    )
    files.extend(
        Path(__file__).with_name(k + ".py").resolve()
        for k in (
            "futures_hold_retry",
            "stitches_rights_grade",
            "reversals_panel_live",
            "stitches_rights",
        )
    )
    seal(q / "dispatch.json", files, check)


def launches(root, mode, r, pre, cpu, check):
    path = location(root, mode, r)
    cmd = argv(pre, path, r)
    if mode == "compact":
        cmd.append("--compact-proofs")
    require(
        (path / "solve.json").exists() or mode == "compact",
        "ordinary purchase belongs to panel",
    )
    paid = call(path, cmd, cpu, "solve", (0, 3), check or mode == "regular")
    report = read(path / "run/RESULT.json")
    require(
        report["online_work"] == int(r["remaining"])
        and report["online_used"] <= report["online_work"],
        "cap",
    )
    require(
        bool(report["settings"].get("compact_proofs")) == (mode == "compact"), "flag"
    )
    return path, paid, report


def events(path):
    history = ledger(path / "run")
    proofs = [e for e in history if e["event"] == "proof" and e["reason"] == "final"]
    require(
        len({e["final_step"] for e in proofs}) == len(proofs)
        and all(0 <= e["final_step"] < 3 for e in proofs),
        "terminal order",
    )
    return {e["final_step"]: e for e in proofs}


def verify_event(exe, where, folder, event, origin, cpu, check):
    step = event["final_step"]
    source = folder / "run" / event["dir"]
    script = source / "verify.l3"
    proof = source / "proof.txt"
    require(
        0 < event["proof_allowance"] <= SIZES[step]
        and event["work"] <= event["proof_allowance"]
        and 0 <= event["verify_work"] <= event["verify_allowance"] <= 1000000,
        "terminal charge",
    )
    part = {
        "production": event["work"],
        "verification": event["verify_work"],
        "verified": int(event["verified"]),
        "native_stop": event["stop"],
        "prod_limit": event["proof_allowance"],
        "verify_limit": event["verify_allowance"],
        "compact_status": event.get("compact_status", "ordinary"),
        "candidate": str(proof),
        "proof_bytes": 0,
        "bound": 0,
        "verifier_work": 0,
        "verifier_cpu": 0,
        "status": "absent",
    }
    if not proof.exists() or not script.exists():
        require(not event["verified"], "missing proof")
        return part
    with proof.open("rb") as stream:
        claim = fields(stream.readline().decode(), "topology_certify")
    require(
        claim["scope"] == "all_topologies"
        and claim["scoring"] == "unit_free_internal_fixed_reference_ua"
        and claim["observations_sha256"] == origin["alignment"]
        and claim["reference_sha256"] == origin["reference"],
        "wrong proof identity",
    )
    status = verify_candidate(
        exe, where, source, claim, event["verify_allowance"], cpu, check
    )
    # This is QA. The original controller's charge remains the policy charge.
    require(
        status["work"] == event["verify_work"]
        and status["verified"] == int(event["verified"]),
        "replay disagreement",
    )
    if status["verified"]:
        require(
            event["lower_bound"] == status["bound"]
            and event["upper_bound"] == int(claim["upper_bound"]),
            "claim drift",
        )
    require(
        (where / "verify.l3").read_bytes() == script.read_bytes(), "script mismatch"
    )
    mode = part["compact_status"]
    require(mode in ("compact", "full", "ordinary"), "nonterminal mode")
    return {
        **part,
        "status": status["status"],
        "bound": status["bound"],
        "verifier_work": status["work"],
        "verifier_cpu": status["cpu"],
        "proof_sha": digest(proof),
        "proof_bytes": proof.stat().st_size,
        "source": digest(source / "source.pb"),
        "witness": digest(source / "witness.pb"),
        "script": digest(script),
        "receipt": status["receipt"],
        "pin": status["pin"],
        "phase": claim["lower_phase"],
        "version": int(claim["proof_version"]),
        "claim": int(claim["lower_bound"]),
        "upper": int(claim["upper_bound"]),
        "structural": int(claim["structural_lower"]),
        "weighted": int(claim["weighted_lower"]),
        "blocks": int(claim["structural_rows"]),
        "weights": int(claim["weight_rows"]),
        "cutoffs": int(claim["reprice_rows"]),
        "omitted_blocks": event.get("omitted_blocks", 0),
        "omitted_weights": event.get("omitted_weights", 0),
        "omitted_cutoffs": event.get("omitted_cutoffs", 0),
    }


def run(root, mode, policy, cpus, check, installer=None):
    lock(root, True)
    h = root / "panel"
    q = root / "retry"
    starts = collection(h / "rights", "opening")
    pre = (
        root.parent / PRIOR / "release/final"
        if mode == "regular"
        else installer or root / "release/final"
    )
    exe = pre / "bin/larch3"
    rows = [r for r in schedule(root) if r["policy"] == policy]
    work = q / mode
    work.mkdir(parents=True, exist_ok=True)
    pins = [q / "dispatch.json", exe]
    if mode == "regular":
        source = h / ("live-" + policy + ".tsv")
        pins.append(source)
        basis = [collection(h / "rights", p) for p in ("opening", "tbr", "label")]
        actual = {key(r): r for r in read_rows(source)}
        require(set(actual) == set(map(key, rows)), "ordinary roster")
    seal(work / (policy + "-launch.json"), pins, check)

    def job(r, cpu):
        g, c, p = key(r)
        origin = starts[owner(r)]
        common = {"group": g, "case": c, "policy": p, "mode": mode}
        folder, paid, report = launches(root, mode, r, pre, cpu, check)
        ev = events(folder)
        where = q / "audit" / mode / g / c / p
        parts = []
        for i in range(3):
            part = (
                verify_event(exe, where / str(i), folder, ev[i], origin, cpu, check)
                if i in ev
                else {
                    "status": "not_requested",
                    "bound": 0,
                    "production": 0,
                    "verification": 0,
                    "verified": 0,
                    "proof_bytes": 0,
                    "verifier_work": 0,
                    "verifier_cpu": 0,
                    "compact_status": "absent",
                }
            )
            parts.append({**common, "step": i, **part})
        require(
            sum(x["production"] for x in parts) == report["fresh_proof_work"]
            and sum(x["verification"] for x in parts) == report["fresh_verify_work"],
            "terminal total",
        )
        total = int(r["spent"]) + RESERVE + report["online_used"]
        require(
            total <= CAP
            and max(x["bound"] for x in parts) == (report["lower_bound"] or 0),
            "terminal owner",
        )
        record = {
            **common,
            "folder": str(folder),
            "archive": digest(folder / "run/LEDGER.jsonl"),
            "result": digest(folder / "run/RESULT.json"),
            "command": digest(folder / "solve.json"),
            "paid": total,
            "work": report["online_used"],
            "production": report["fresh_proof_work"],
            "verification": report["fresh_verify_work"],
            "price": report["best_checked"]["TOTAL"],
            "lower": report["lower_bound"] or 0,
            "cpu": paid["cpu_s"],
        }
        deferred = []
        if mode == "regular":
            row = actual[key(r)]
            initial, previous, _ = prefix([s[owner(r)] for s in basis], row)
            require(
                total == int(row["total"]) and previous["lower"] == int(row["floor"]),
                "preserved route",
            )
            cutoff = initial["lower"]
            billed = total
            for phase in ("small", "large"):
                result = retry(
                    phase,
                    exe,
                    q / "retry7" / g / c / p,
                    folder / "run",
                    ev,
                    origin,
                    cutoff,
                    billed,
                    cpu,
                    check,
                )
                deferred.append({**common, **result})
                billed += result["header"] + result["work"]
                cutoff = max(cutoff, result["bound"])
            require(billed <= CAP, "retry cap")
        return record, parts, deferred

    outputs = lanes(rows, cpus, job)
    for i, name in enumerate(("runs", "proofs", "retry7")):
        if i == 2 and mode != "regular":
            continue
        data = [x[0] for x in outputs] if not i else [t for x in outputs for t in x[i]]
        save(work / (policy + "-" + name + ".tsv"), data, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("mode", choices=("freeze", "regular", "compact"))
    cli.add_argument("policies", nargs="*")
    cli.add_argument("--install", type=Path)
    cli.add_argument("--cpus", default="7,15")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    if a.mode == "freeze":
        lock(a.archive.resolve(), a.check)
    else:
        for policy in a.policies or ORDER:
            require(policy in ORDER, "policy")
            tic = monotonic()
            run(
                a.archive.resolve(),
                a.mode,
                policy,
                list(map(int, a.cpus.split(","))),
                a.check,
                a.install,
            )
            print(a.mode, policy, "seconds", monotonic() - tic, flush=True)
