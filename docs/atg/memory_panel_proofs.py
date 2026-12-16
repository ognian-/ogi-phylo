"""Exploratory equal-funding proof rerun on each pre-search and final owner."""

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from memory_panel_plan import install
from reach_panel_proofs import process
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

PROTOCOL = {
    "scope": "Added before outcome review. Reprice each common post-wide owner and every terminal subject to one equal 3M proof allocation and 500M verification limit.",
    "identity": "One issuance per exact case, grammar bytes and terminal literal pair in each population. Keep separate owners on every alignment. Report unverified attempts separately.",
    "comparison": "Signed terminal minus matched prefix receipt. Record only positive lower gains after retaining prefix, pre-existing and live evidence. Charge actual production and verification separately.",
}


def stage(q, terminal, check):
    root = q / "panel"
    path = root / "repricing"
    if not check:
        path.mkdir(exist_ok=True)
    save(path / "protocol.json", PROTOCOL, check)
    pin(root / "controls-launch.json")
    files = [
        root / "controls-launch.json",
        q / "policy/roster.tsv",
        root / "snapshots.tsv",
        path / "protocol.json",
        Path(__file__),
        Path(__file__).with_name("resume_policy_terminal.py"),
        Path(__file__).with_name("reach_panel_proofs.py"),
        install(q) / "bin/larch3",
    ]
    if terminal:
        pin(root / "audit.json")
        files.extend([root / "audit.json", root / "history.tsv", path / "prefix.tsv"])
    stage_name = "final" if terminal else "prefix"
    seal(path / (stage_name + "-launch.json"), files, check)
    return path, stage_name


def owners(q, terminal):
    root = q / "panel"
    specs = {r["case"]: r for r in read_rows(q / "policy/roster.tsv")}
    hold = {r["case"]: r for r in read_rows(root / "snapshots.tsv")}
    population = read_rows(root / "history.tsv") if terminal else list(specs.values())
    grouped = defaultdict(list)
    for r in population:
        case = r["case"]
        s = specs[case]
        method = r["parent"] if terminal else "prefix"
        branch = (
            root / "branches" / case / method / r["schedule"]
            if terminal
            else Path(s["ledger"]).parent.parent
        )
        receipt = read(branch / "check.stdout")
        g = receipt["grammar"]
        d = branch / "run" / g["snapshot"]
        src = d / "source.pb"
        tree = d / "witness.pb"
        sha = digest(src)
        literal = digest(tree)
        score = int(r["score"] if terminal else s["admission"])
        require(
            sha == g["source_sha256"]
            and literal == g["witness_sha256"] == receipt["best_checked"]["file_sha256"]
            and score == g["total"] == receipt["best_checked"]["TOTAL"]
            and receipt["scope"] == "all_topologies"
            and receipt["observations_sha256"] == s["alignment"]
            and receipt["reference_sha256"] == s["reference"]
            and digest(branch / "check.stdout") == r["receipt"],
            "wrong proof owner",
        )
        prior = max(
            (int(v) for v in (hold[case]["floor"], s["floor"]) if v), default=None
        )
        grouped[case, sha, literal].append(
            {
                "case": case,
                "method": method,
                "schedule": r["schedule"] if terminal else "prefix",
                "score": score,
                "source_total": g["total"],
                "source": str(src),
                "tree": str(tree),
                "owner_sha": sha,
                "literal_sha": literal,
                "prior": prior,
                "live_lower": receipt["lower_bound"],
                "alignment": s["alignment"],
                "reference": s["reference"],
            }
        )
    return list(grouped.items())


def main(q, cpus, terminal, check):
    path, name = stage(q, terminal, check)
    tasks = owners(q, terminal)
    print(name, len(tasks), "distinct pairs", flush=True)
    packets = [
        (path / name, install(q) / "bin/larch3", cpu, tasks[i :: len(cpus)], check)
        for i, cpu in enumerate(cpus)
    ]
    with ProcessPoolExecutor(len(cpus)) as pool:
        out = [r for group in pool.map(process, packets) for r in group]
    out.sort(key=lambda r: (r["case"], r["method"], r["schedule"]))
    file = path / (name + ".tsv")
    table(file, out, check=check or file.exists())
    print(file, len(out), digest(file), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--final", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.final, args.check)
