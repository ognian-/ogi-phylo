"""Reconcile the E0 slate and independent replays after the decision lock.

Reads the pinned replay receipts from geo_actions.py. The optional --check
compares fresh ledger reconstructions against every exported row. No model or
post hoc selection enters this program.
"""

import argparse
import contextlib
import csv
import hashlib
import io
import json
import os
import shutil
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import realize_actions as ra
from directed_oracle import catalog, fields, menu_for, native, parse_tree
from frontier_actions import (
    command,
    digest,
    folded,
    ledger,
    read,
    require,
    table,
    write,
)
from geo_actions import CASES, ROUNDS, SETTINGS, affinity, design, roster
from survive_actions import search

ID = ("case", "candidate_id", "pack", "anchor", "partner")
CORE = (
    "lower_bound",
    "upper_bound",
    "gap",
    "grammar",
    "observations_sha256",
    "reference_sha256",
    "globally_optimal",
    "status",
)
FACTS = ("TOTAL", "actual_UA", "literal_sha256")


def pin_choices(base, folder, plan, check):
    """Validate balanced, locked choices against the actual candidate menu."""
    source = base / "predict/choices.tsv"
    seal = base / "predict/freeze.json"
    frozen = read(seal)
    require(frozen["choices_sha256"] == digest(source), "forecast pin")
    with source.open() as f:
        choices = list(csv.DictReader(f, delimiter="\t"))
    keys = {(r["case"], r["model"]) for r in choices}
    models = {m for _, m in keys}
    require(
        models
        and len(keys) == len(choices)
        and keys == {(case, m) for case in CASES for m in models},
        "incomplete rankings",
    )
    for r in choices:
        require(r["case"] + "/" + r["candidate_id"] in plan["jobs"], "unknown action")
    for path in (source, seal):
        saved = folder / path.name
        if not check and not saved.exists():
            shutil.copyfile(path, saved)
        require(digest(path) == digest(saved), "decision replaced")
    return digest(source)


def checked_tree(path, source, score, ua):
    x = native(path)
    leaves, _, _, total, actual_ua = parse_tree(x, literal=True)
    require(
        (x.reference, leaves) == source and (total, actual_ua) == (score, ua),
        ("literal", path),
    )


def grammar(run, commit):
    path = run / commit["snapshot"] / "source.pb"
    with contextlib.redirect_stdout(io.StringIO()):
        menu = menu_for([path])
        require(menu.u.chart("stored")[0] == commit["total"], ("stored DP", path))
        edges, tokens = catalog(menu)
    return {k: d for k, (m, d) in edges.items() if m is None}, set(tokens.values())


def confirm_install(run, before, applied, arrival, job):
    original, missing = grammar(run, before)
    current, _ = grammar(run, applied) if before != applied else (original, missing)
    later, _ = grammar(run, arrival)
    expected = set(map(tuple, job["tokens"]))
    require(original.keys() <= current.keys() <= later.keys(), "lost admitted edge")
    require(
        expected <= missing and current.keys() - original.keys() == expected,
        "installation differs from nomination",
    )
    require(all(original[k] == current[k] for k in original), "contact collision")
    return len(expected)


def replay(run, events, commits, result, receipt):
    fields(receipt, {k: result[k] for k in CORE}, run)
    fields(
        receipt["best_checked"],
        {
            "file_sha256": digest(run / "witness.pb"),
            **{k: result["best_checked"][k] for k in FACTS},
        },
        run,
    )
    require(receipt["grammar_commits"] == len(commits), "lost grammar commit")
    proofs = [e for e in events if e["event"] == "proof"]
    evidence = {e["dir"]: e for e in receipt["evidence"]}
    require(
        len(proofs) == result["attempts"]
        and len(evidence)
        == len(receipt["evidence"])
        == receipt["proofs"]
        == sum(p["verified"] for p in proofs),
        "proof count",
    )
    for e in proofs:
        require(e["verified"] == (e["dir"] in evidence), "unreplayed proof")
        if not e["verified"]:
            require(
                e["lower_bound"] is None and e["upper_bound"] is None,
                "unverified bound",
            )
            continue
        p = run / e["dir"]
        fields(
            evidence[e["dir"]],
            {
                "proof_sha256": digest(p / "proof.txt"),
                "source_file_sha256": digest(p / "source.pb"),
                "witness_file_sha256": digest(p / "witness.pb"),
                **{k: e[k] for k in ("lower_bound", "upper_bound", "snapshot")},
            },
            e["dir"],
        )
    return proofs


def grade(packet):
    folder, key, plan, j, prefix, costs = packet
    root = folder / "runs" / key
    run = root / "run"
    require(not (root / "failure.json").exists(), ("controller failure", key))
    solved, checked = (read(root / name) for name in ("solve.json", "check.json"))
    cmd = list(map(str, command(root, plan, j)))
    require(
        solved["returncode"] in (0, 3) and solved["argv"][-len(cmd) :] == cmd,
        "solver command",
    )
    require(
        checked["returncode"] == 0
        and checked["argv"][-5:]
        == ["-B", plan["helper"], str(run), "--larch3", plan["exe"]],
        "replay command",
    )
    result, receipt = read(run / "RESULT.json"), read(root / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    donors = [*j["prefix"][1:], *j["actions"], j["next"]]
    require(
        not result["pending"]
        and not result["deferred_donors"]
        and not result.get("route_work", 0),
        "incomplete or routed",
    )
    require(
        [e["reason"] for e in commits]
        == ["bootstrap"] + ["donor"] * len(donors) + ["search"] * ROUNDS,
        "commit order",
    )
    require(
        [e["donor"] for e in commits[1 : 1 + len(donors)]]
        == list(range(1, 1 + len(donors))),
        "donor order",
    )
    require(len(searches) == result["searches"] == ROUNDS, "search count")
    fields(
        result["settings"],
        {
            "unguided": True,
            "shared_grammar": True,
            "rounds": ROUNDS,
            "slice_jobs": 1,
            "seed": 788039,
            "proof_candidates": 0,
            "proof_work": 250000,
        },
        "schedule",
    )
    for i, src in enumerate([j["prefix"][0], *donors]):
        f = run / ("source.pb" if not i else f"donor-{i - 1:06}.pb")
        require(digest(f) == plan["pins"][src], "donor pin")
    for e in commits:
        d = run / e["snapshot"]
        keys = ("epoch", "generation", "total", "ua", "nodes", "edges")
        payload = "LARCH3-G1 " + " ".join(str(e[k]) for k in keys) + "\n"
        for filename, tag in (
            ("source.pb", "source"),
            ("witness.pb", "witness"),
            ("trace.jsonl", "trace"),
        ):
            require(
                digest(d / filename) == e[tag + "_sha256"], ("commit pin", d, filename)
            )
            payload += e[tag + "_sha256"] + "\n"
        signed = payload.encode("ascii")
        require(
            hashlib.sha256(signed).hexdigest() == e["commit_sha256"]
            and (d / "COMMIT.txt").read_bytes()
            == signed + e["commit_sha256"].encode("ascii") + b"\n",
            ("commit manifest", d),
        )
    before = commits[len(j["prefix"]) - 1]
    applied = commits[len(donors) - 1]
    arrival = commits[len(donors)]
    submitted = commits[len(j["prefix"]) : len(donors)]
    installed = confirm_install(run, before, applied, arrival, j)
    owner = native(run / "source.pb")
    source = (owner.reference, parse_tree(owner, literal=True)[0])
    trail = commits[len(donors) :]
    for i, e in enumerate(trail):
        require(e["jobs"] == i and e["epoch"] == 0, "job accounting")
        checked_tree(run / e["snapshot"] / "witness.pb", source, e["total"], e["ua"])
        if i:
            fields(
                searches[i - 1],
                {
                    "seed": 788039 + i - 1,
                    "start_total": trail[i - 1]["total"],
                    "total": e["total"],
                    "actual_ua": e["ua"],
                    "guided": False,
                    "exact": True,
                },
                "continuation",
            )
    best = result["best_checked"]
    checked_tree(run / "witness.pb", source, best["TOTAL"], best["actual_UA"])
    require(best["TOTAL"] <= trail[-1]["total"], "lost terminal tree")
    row = {
        **{k: j[k] for k in ID},
        "ok": 1,
        "donors": len(submitted),
        "accepted": sum(e["accepted"] for e in submitted),
        "installed": installed,
        "complete": 1,
        "next_accepted": int(arrival["accepted"]),
        "prefix_sha": before["source_sha256"],
        "prefix": before["total"],
        "action": applied["total"],
        "arrival": arrival["total"],
        "action_gain": before["total"] - applied["total"],
        "next_gain": applied["total"] - arrival["total"],
        "searches": len(searches),
        "search1": trail[1]["total"],
        "literal": best["TOTAL"],
        "ua": best["actual_UA"],
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "gap": receipt["gap"],
        "proofs": receipt["proofs"],
        "jobs": trail[-1]["jobs"],
        "profile_work": result["profile_work"],
        "proof_work": sum(p["work"] + p["guide_work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
        **{k: trail[-1][k] for k in ("chart_work", "membership_work", "producer_work")},
        "wall_ns": result["wall_ns"],
        "solve_cpu": solved["cpu_s"],
        "check_cpu": checked["cpu_s"],
        **ra.verify_prefix(root, j),
    }
    row["work"] = sum(
        row[k]
        for k in (
            *ra.SESSION,
            "profile_work",
            "recovery_work",
            "price_work",
            "proof_work",
            "verify_work",
        )
    )
    row["folded"] = folded(prefix, j["contacts"])
    row["alias_gap"] = row["action"] - row["folded"]
    require(row["alias_gap"] >= 0, "folded cost")
    fields(row, costs, ("physical oracle", key))
    row.update({f"search{i}": trail[i]["total"] for i in range(2, ROUNDS + 1)})
    return row


def packets(base, folder, plan):
    def records(path):
        return map(json.loads, (base / "physical" / path).read_text().splitlines())

    future = {
        (r["case"], x["id"]): x["physical"]
        for r in records("test-next.jsonl")
        for x in r["next"]
    }
    current = {
        (r["case"], x["id"]): (r["stages"][2], x["physical"])
        for r in records("test.jsonl")
        for x in r["candidates"]
    }
    require(
        future.keys() == current.keys() and len(future) == len(plan["jobs"]),
        "unmatched future",
    )
    for key, j in sorted(plan["jobs"].items()):
        entry = (j["case"], j["candidate_id"])
        stage, oracle = current[entry]
        prices = {
            "prefix": oracle["before"],
            "action": oracle["after"],
            "folded": oracle["folded"],
            "arrival": future[entry],
        }
        subset = {k: plan[k] for k in ("settings", "exe", "helper")}
        subset["pins"] = {
            p: plan["pins"][p] for p in (*j["prefix"], *j["actions"], j["next"])
        }
        yield folder, key, subset, j, stage, prices


def pairs(rows):
    """Compare equal requested contacts, first within job and then by founder."""
    data = {(r["case"], r["candidate_id"]): r for r in rows}
    out = []
    for mode in ("graft", "split"):
        matched = []
        for case in CASES:
            for slot in range(3):
                packed = data[case, f"{slot}-packed"]
                other = data[case, f"{slot}-{mode}"]
                fields(
                    other,
                    {k: packed[k] for k in ("anchor", "partner", "folded")},
                    (case, slot),
                )
                matched.append((packed, other))
        for k in (
            "action",
            "arrival",
            *(f"search{i + 1}" for i in range(ROUNDS)),
            "literal",
            "gap",
            "work",
            "verify_work",
        ):
            diff = [p[k] - q[k] for p, q in matched]
            grouped = [sum(diff[start : start + 3]) for start in range(0, len(diff), 3)]
            advantage = [
                d
                for d, (p, q) in zip(diff, matched, strict=True)
                if p["arrival"] > q["arrival"]
            ]
            out.append(
                {
                    "mode": mode,
                    "measure": k,
                    "saved": sum(diff),
                    "wins": sum(d > 0 for d in diff),
                    "losses": sum(d < 0 for d in diff),
                    "founder_wins": sum(d > 0 for d in grouped),
                    "founder_losses": sum(d < 0 for d in grouped),
                    "arrival_wins": len(advantage),
                    "still_lower": sum(d > 0 for d in advantage),
                    "now_higher": sum(d < 0 for d in advantage),
                }
            )
    return out


def analyze(base, workers, check):
    out = base / "actions"
    folder = out / "held"
    plan = read(folder / "PLAN.json")
    choices = pin_choices(base, folder, plan, check)
    prior = list(map(Path, plan["prior"]))
    require(roster(base, prior) == read(folder / "founders.json"), "roster mismatch")
    require(
        json.loads(json.dumps(design(base, prior, Path(plan["install"])))) == plan,
        "input pin",
    )
    require(
        digest(folder / "driver.py") == plan["driver"] and plan["settings"] == SETTINGS,
        "driver pin",
    )
    pin = digest(folder / "PLAN.json")
    fields(
        read(folder / "SEALED.json"),
        {"plan": pin, "attempted": 720, "failed": 0},
        "incomplete execution",
    )
    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(pool.map(grade, packets(base, folder, plan), chunksize=4))
    starts = {}
    for row in rows:
        require(
            row["prefix_sha"] == starts.setdefault(row["case"], row["prefix_sha"]),
            "different prefixes",
        )
    comparisons = pairs(rows)
    table(out / "held.tsv", rows, check)
    search(folder, check)
    table(out / "pairs.tsv", comparisons, check)
    summary = {
        "rows": len(rows),
        "founders": len(starts),
        "errors": 0,
        "plan": pin,
        "choices": choices,
        "table": digest(out / "held.tsv"),
        "search": digest(out / "search.tsv"),
        "pairs": digest(out / "pairs.tsv"),
        "sums": {
            k: sum(r[k] for r in rows)
            for k in (
                "proofs",
                "attempts",
                "searches",
                "donors",
                "accepted",
                "installed",
                "next_accepted",
                "work",
            )
        },
    }
    if check:
        require(summary == read(folder / "SUMMARY.json"), "changed grades")
    else:
        write(folder / "SUMMARY.json", summary)
    print(summary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    op = parser.add_mutually_exclusive_group(required=True)
    op.add_argument("--grade", action="store_true")
    op.add_argument("--check", action="store_true")
    args = parser.parse_args()
    analyze(args.archive.resolve(), len(affinity(args.cpus)), args.check)


if __name__ == "__main__":
    main()
