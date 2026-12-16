"""Pay for distinct sealed disagreement nominations and audit their receipts."""

import argparse
import sys
from itertools import pairwise
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from adapt_grade_branch import check_proofs
from construct_panel_donors import call, lanes
from construct_spectral import SEED, shape_id
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree
from phase_tie_repair import materialize, rooted, snapshot
from response_work import SESSION, intake
from survive_predict import read_rows


def measure(q, install, grouping, donor, cpu, check):
    item = grouping[0]
    shape = rooted(item["tree"])
    price = item["cost"]
    require(shape_id(shape) == item["shape"], "name mismatch")
    require(
        all((r["tree"], r["cost"]) == (item["tree"], price) for r in grouping), "alias"
    )
    source = Path(donor["source"])
    start = Path(donor["snapshot"])
    _, basis, four = snapshot(start / "witness.pb")
    folder = q / "spectral/physical" / item["case"] / item["shape"]
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    literal = folder / "donor.pb"
    require(not check or literal.exists(), "missing physical donor")
    x = ft.data(f"literal-{SEED}/{item['case']}")
    require(
        materialize(x, shape, literal) == price
        and snapshot(literal) == (shape, basis, price),
        "Sankoff or observation mismatch",
    )
    run = folder / "run"
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--grammar-snapshot",
        start,
        "--donor",
        literal,
        "--out",
        run,
        "--unguided",
        "--rounds",
        "4",
        "--slice-jobs",
        "2",
        "--seed",
        "788039",
        "--proof-candidates",
        "0",
        "--seconds",
        "120",
        "--search-seconds",
        "16",
        "--proof-work",
        "3000000",
        "--proof-total-work",
        "3000000",
        "--verify-work",
        "120000000",
        "--proof-preflight",
    ]
    solve = call(folder, args, cpu, "solve", (0, 3), check)
    audit = call(
        folder,
        [sys.executable, "-B", replay, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    best = receipt["best_checked"]
    total = best["TOTAL"]
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = [e for e in events if e["event"] == "proof"]
    require(
        [e["reason"] for e in commits]
        == ["bootstrap", "donor", *(["search"] * result["searches"])]
        and receipt["grammar_commits"] == len(commits)
        and result["searches"] <= 4
        and commits[0]["total"] == four == int(donor["start"])
        and commits[1]["total"] <= price <= int(donor["terminal"])
        and last_monotone(commits)
        and receipt["scope"] == "all_topologies"
        and total == commits[-1]["total"] == result["best_checked"]["TOTAL"]
        and digest(literal) == digest(run / "donor-000000.pb")
        and digest(source) == digest(run / "source.pb")
        and digest(run / "import/COMMIT.txt") == digest(start / "COMMIT.txt")
        and digest(run / "import/witness.pb")
        == digest(start / "witness.pb")
        == donor["sha256"]
        and digest(run / "witness.pb") == best["file_sha256"],
        "wrong restart or endpoint",
    )
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    check_proofs(run, proofs, {c["snapshot"]: c for c in commits}, receipt)
    require(
        intake(run, events, commits)
        + sum(p.stat().st_size for p in (run / "import").iterdir())
        == result["profile_work"],
        "profile accounting",
    )
    work = sum(commits[-1][k] for k in SESSION) + sum(
        result[k]
        for k in (
            "fresh_proof_work",
            "fresh_verify_work",
            "profile_work",
            "price_work",
            "recovery_work",
        )
    )
    return {
        "case": item["case"],
        "candidate_id": item["candidate_id"],
        "shape": item["shape"],
        "aliases": ",".join(r["selection"] for r in grouping),
        "outside_donor_menu": int(item["outside_donor_menu"]),
        "four": four,
        "wide": int(donor["terminal"]),
        "donor": price,
        "arrival": commits[1]["total"],
        "score": total,
        "jobs": commits[-1]["jobs"],
        "rounds": result["searches"],
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "work": work,
        "solve_cpu": solve["cpu_s"],
        "check_cpu": audit["cpu_s"],
        "rss_kib": max(solve["rss_kib"], audit["rss_kib"]),
        "donor_sha": digest(literal),
        "receipt": digest(folder / "check.stdout"),
    }


def last_monotone(commits):
    return all(a["total"] >= b["total"] for a, b in pairwise(commits))


def main(q, install, cpus, check):
    sys.path.insert(0, str(ft.TESTS))
    import repl  # noqa: F401

    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(root, freeze["files"])
    ep.require_pins(ep.SOURCE, freeze["source"])
    ep.require_pins(q, freeze["inputs"])
    nominees = read(root / "nominations.json")
    inputs = {
        (r["case"], r["candidate_id"]): r
        for r in read_rows(q / "panel/donors.tsv")
        if r["mode"] == "wide"
    }
    grouped = {}
    files = [
        root / "freeze.json",
        Path(__file__),
        Path(__file__).with_name("construct_panel_donors.py"),
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
    ]
    for row in nominees:
        key = row["case"], row["candidate_id"]
        inp = inputs[key]
        files.extend([Path(inp["source"]), Path(inp["snapshot"]) / "COMMIT.txt"])
        grouped.setdefault((*key, row["shape"]), []).append(row)
    lock = {"launch.json": ep.encode({str(p): digest(p) for p in files})}
    ep.publish(root, lock, check or (root / "launch.json").exists())
    rows = lanes(
        list(grouped),
        cpus,
        lambda key, cpu: measure(q, install, grouped[key], inputs[key[:2]], cpu, check),
    )
    path = root / "physical.tsv"
    table(path, rows, check=check or path.exists())
    print(len(nominees), len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--install", type=Path, required=True)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(
        args.archive.resolve(), args.install.resolve(), affinity(args.cpus), args.check
    )
