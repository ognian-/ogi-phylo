"""Replay paired phase C inputs and allowances with a shared grammar.

From the repository root, with the historical results in a sibling checkout

  python3 -B docs/atg/qualify_grammar.py --larch3 build/larch3 \
    --out /tmp/grammar --cpus 0,1,2,3
  python3 -B docs/atg/qualify_grammar.py --larch3 build/larch3 \
    --out /tmp/start --cases Startmat --cpus 0

Each guided/unguided pair uses the same CPU. Use --phase-c to rerun the
original policy. The default table also reports the prior archived bounds.
A positive gain is better. The two d4 variants reuse tied literal inputs.
"""

import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from qualify_joint import (
    EXACT,
    PANEL,
    PINS,
    REPLAY,
    ROOT,
    digest,
    invoke,
    ledger,
    read,
    require,
    table,
    write,
)

ARCHIVE = ROOT.parent / "ogi-phylo-results" / "atg-joint.Ln5gNkRl"
BUDGET = (
    "seconds",
    "search_seconds",
    "rounds",
    "memory_mib",
    "proof_candidates",
    "proof_work",
    "verify_work",
    "path_work",
    "seed",
)
ARMS = ["guided", "unguided"]


def trial(archive, case, pins):
    start = case == "Startmat"
    base = archive / "paired"
    settings, prior = {}, {}
    for arm in ARMS:
        source = archive / f"start-{arm}" if start else base / f"{case}-01" / arm
        run = source / "run"
        result = read(run / "RESULT.json")
        current = {k: result["settings"][k] for k in BUDGET}
        require(not settings or settings == current, f"unmatched budgets for {case}")
        settings = current
        prior[arm] = {k: result[k] for k in ("lower_bound", "upper_bound", "wall_ns")}
        if arm == "guided":
            files = [run / "source.pb", run / "donor-000000.pb"]
            basis = {k: result[k] for k in PINS}
        else:
            require(all(result[k] == basis[k] for k in PINS), case)
            require(all(digest(run / p.name) == digest(p) for p in files), case)
    if start:
        expected = [
            "d10922baf7b61cc1e1d29ade06415e00ee4921705d08f0341912aacbc85df1f2",
            "170bcd79dadfa5cdcc04587c57f1ebf55a09832ef9933404bd3162bc2e753846",
        ]
        order = ARMS
    else:
        original = next(
            t for t in read(base / "PLAN.json")["trials"] if t["case"] == case
        )
        expected = [original[k]["file_sha256"] for k in ("source", "donor")]
        order = original["order"]
    require([digest(p) for p in files] == expected, f"stale input for {case}")
    paths = [str(p) for p in files]
    pins.update(zip(paths, expected, strict=True))
    return {
        "case": case,
        "prior": prior,
        "settings": settings,
        "files": paths,
        "basis": basis,
        "order": order,
    }


def validate_tree(path, basis, total, ua):
    # Recompute each literal on its own actual edge labels, including UA.
    from repl import check_identity
    from replay import literal_pin, native, parse_tree

    graph = native(path)
    tree = parse_tree(graph, literal=True)
    check_identity(basis, tree[0], graph.reference, graph.reference_id)
    require(tree[-2:] == (total, ua), f"literal differs at {path}")
    return literal_pin(graph, tree)


def collect(args, t, arm, folder):
    run = folder / "run"
    process = read(folder / "joint.json")
    require(process["returncode"] in (0, 3), "joint failed")
    check = invoke(
        [sys.executable, "-B", str(REPLAY), str(run), "--larch3", args.larch3],
        folder,
        "replay",
        None,
    )
    require(check["returncode"] == 0, "external replay rejected result")
    receipt = read(folder / "replay.stdout")
    result = read(run / "RESULT.json")
    settings = result["settings"]
    require(settings.get("shared_grammar", False) != args.phase_c, "wrong controller")
    require(settings["unguided"] == (arm == "unguided"), "wrong arm")
    require(
        all(settings[k] == v for k, v in t["settings"].items()), "run budget mismatch"
    )
    require(all(receipt[k] == t["basis"][k] for k in PINS), "wrong basis")
    require(
        receipt["source_file_sha256"] == digest(Path(t["files"][0])),
        "different founder",
    )
    require(
        digest(run / "donor-000000.pb") == digest(Path(t["files"][1])),
        "different donor",
    )
    require(
        (process["returncode"] == 0) == receipt["globally_optimal"],
        "exit status mismatch",
    )
    best = result["best_checked"]
    literal = validate_tree(
        run / "witness.pb", t["basis"], best["TOTAL"], best["actual_UA"]
    )
    require(literal == best["literal_sha256"], "stale checked witness")
    grammar = result.get("grammar") or {}
    if grammar:
        snapshot = run / grammar["snapshot"]
        require(
            snapshot.resolve().parent == run and (snapshot / "COMMIT.txt").is_file(),
            "missing commit",
        )
        validate_tree(
            snapshot / "witness.pb", t["basis"], grammar["total"], grammar["ua"]
        )
    records = ledger(run)
    proofs = [e for e in records if e["event"] == "proof"]
    commits = [e for e in records if e["event"] == "commit"]
    if commits:
        require(commits[-1]["snapshot"] == grammar["snapshot"], "stale final commit")
    if not args.phase_c:
        require(
            grammar or result["pending"] or result["exhausted"],
            "no committed or pending grammar",
        )
    lower, upper = receipt["lower_bound"], receipt["upper_bound"]
    if t["case"] in EXACT:
        require(
            lower == upper == EXACT[t["case"]] and not result["searches"],
            "expected closure before search",
        )
    prior = t["prior"][arm]
    return {
        "case": t["case"],
        "cpu": t["cpu"],
        "arm": arm,
        "status": receipt["status"],
        "stop": result["stop"],
        "searches": result["searches"],
        "lower": lower,
        "upper": upper,
        "gap": receipt["gap"],
        "checked": best["TOTAL"],
        "ua": best["actual_UA"],
        "grammar_total": grammar.get("total"),
        "first_commit": commits[0]["total"] if commits else None,
        "commits": len(commits),
        "pending": result.get("pending"),
        "exhausted": result.get("exhausted"),
        "generation": grammar.get("generation"),
        "snapshot": grammar.get("snapshot"),
        "source_sha256": grammar.get("source_sha256"),
        "literal_sha256": literal,
        "previous_lower": prior["lower_bound"],
        "previous_upper": prior["upper_bound"],
        "proof_attempts": len(proofs),
        "replayed": receipt["proofs"],
        "proof_work": sum(p["work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
        "grammar_work": sum(p.get("grammar_work", 0) for p in proofs),
        "grammar_cuts": sum(p.get("grammar_cuts", 0) for p in proofs),
        "grammar_cases": sum(p.get("grammar_cases", 0) for p in proofs),
        "requests": result.get("requests"),
        "request_work": result.get("request_work"),
        "conditional_work": result.get("conditional_work"),
        "recovery_work": result.get("recovery_work"),
        "witness_gap": result.get("witness_gap"),
        "profile_work": result["profile_work"],
        "wall_s": process["elapsed_s"],
        "external_replay_s": check["elapsed_s"],
    }


def lane(args, cpu, trials):
    os.sched_setaffinity(0, {cpu})
    rows, failures = [], []
    for t in trials:
        pending = []
        for arm in t["order"]:
            folder = args.out / t["case"] / arm
            folder.mkdir(parents=True)
            command = [
                args.larch3,
                "joint",
                "--source",
                t["files"][0],
                "--donor",
                t["files"][1],
                "--out",
                str(folder / "run"),
            ]
            if not args.phase_c:
                command.append("--shared-grammar")
            if arm == "unguided":
                command.append("--unguided")
            for key, value in t["settings"].items():
                command += ["--" + key.replace("_", "-"), str(value)]
            try:
                info = invoke(command, folder, "joint", t["settings"]["seconds"] + 90)
                print(t["case"], arm, info["returncode"], info["elapsed_s"], flush=True)
                pending.append((arm, folder))
            except (OSError, subprocess.SubprocessError) as err:
                failures.append((t["case"], arm, str(err)))
        for arm, folder in pending:
            try:
                record = collect(args, t, arm, folder)
                print(
                    t["case"],
                    arm,
                    "verified",
                    record["lower"],
                    record["upper"],
                    flush=True,
                )
                rows.append(record)
            except (
                OSError,
                ValueError,
                KeyError,
                TypeError,
                AssertionError,
                subprocess.SubprocessError,
            ) as err:
                failures.append((t["case"], arm, str(err)))
                print(failures[-1], file=sys.stderr, flush=True)
    return rows, failures


def differences(rows, cases):
    data = {(r["case"], r["arm"]): r for r in rows}
    for case in cases:
        g, u = (data.get((case, arm)) for arm in ARMS)
        if not g or not u:
            continue

        def gain(a, b, field):
            return None if None in (a[field], b[field]) else a[field] - b[field]

        yield {
            "case": case,
            "cpu": g["cpu"],
            "lower_gain": gain(g, u, "lower"),
            "upper_gain": gain(u, g, "upper"),
            "gap_reduction": gain(u, g, "gap"),
            "checked_gain": gain(u, g, "checked"),
            "grammar_gain": gain(u, g, "grammar_total"),
            "same_literal": g["literal_sha256"] == u["literal_sha256"],
            "wall_delta_s": round(g["wall_s"] - u["wall_s"], 6),
        }


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--larch3", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    parser.add_argument("--cases", default=",".join(PANEL))
    parser.add_argument("--phase-c", action="store_true")
    parser.add_argument(
        "--request-work", type=int, help="override shared named proposal budget"
    )
    parser.add_argument("--plan-only", action="store_true")
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    args.larch3 = str(args.larch3.resolve(strict=True))
    args.out, args.archive = args.out.resolve(), args.archive.resolve()
    cases, cpus = args.cases.split(","), [int(c) for c in args.cpus.split(",")]
    if len(set(cases)) != len(cases) or set(cases) - set(PANEL + ["Startmat"]):
        parser.error("select unique cases from d1..d10,d4-native,d4-combined,Startmat")
    if len(set(cpus)) != len(cpus) or not set(cpus) <= os.sched_getaffinity(0):
        parser.error("select distinct available CPUs")
    if args.out.exists() or args.out.is_relative_to(args.archive):
        parser.error("choose a new output directory outside the archive")
    tests = ROOT / "tests/topology_certify"
    sys.path.insert(0, str(tests))
    files = [
        Path(args.larch3),
        Path(__file__).resolve(),
        REPLAY,
        ROOT / "docs/atg/qualify_joint.py",
        tests / "repl.py",
        tests / "replay.py",
    ]
    pins = {str(p): digest(p) for p in files}
    trials = [trial(args.archive, c, pins) for c in cases]
    if args.request_work is not None:
        if args.phase_c or args.request_work <= 0:
            parser.error("--request-work requires a positive shared mode budget")
        for t in trials:
            t["settings"]["request_work"] = args.request_work
    loads = dict.fromkeys(cpus, 0)

    def cost(t):
        return sum(r["wall_ns"] for r in t["prior"].values())

    for t in sorted(trials, key=cost, reverse=True):
        cpu = min(cpus, key=loads.get)
        t["cpu"] = cpu
        loads[cpu] += cost(t)
    args.out.mkdir(parents=True)
    write(
        args.out / "PLAN.json",
        {"phase_c": args.phase_c, "pins": pins, "trials": trials},
    )
    if args.plan_only:
        return 0
    rows, failures = [], []
    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        tasks = [
            pool.submit(lane, args, cpu, [t for t in trials if t["cpu"] == cpu])
            for cpu in cpus
        ]
        for task in tasks:
            records, errors = task.result()
            rows.extend(records)
            failures.extend(errors)
    rows.sort(key=lambda r: (cases.index(r["case"]), r["arm"]))
    table(args.out / "runs.tsv", rows)
    table(args.out / "paired.tsv", list(differences(rows, cases)))
    for path, sha in pins.items():
        if digest(Path(path)) != sha:
            failures.append((path, "input or tool changed"))
    write(args.out / "failures.json", failures)
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main())
