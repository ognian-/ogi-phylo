"""Exploratory paired admission on the ten pre-search founder grammars."""

import argparse
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_records import require, sha, table
from foundry_schedule import REPLAY, request, sources
from foundry_schedule_grade import account


def run(binary, history, out, case, paired, check):
    path = out / case / ("pair" if paired else "control")
    folder = path / "run"
    source = sources(history, "history")[case]
    donor = (
        history / "schedule/history" / case / "early5/0/run/grammar-000000/witness.pb"
    )
    args = request(binary, source, path, "early5", None)
    if paired:
        args += [
            "--coordinate-donors",
            "complement",
            "--donor",
            donor,
            "--coordinate-work",
            2_000_000_000,
        ]
    command = [str(x) for x in args]
    if not check:
        path.mkdir(parents=True)
        (path / "command.json").write_text(json.dumps(command))
        result = subprocess.run(command, check=False, capture_output=True, timeout=600)
        (path / "stdout").write_bytes(result.stdout)
        (path / "stderr").write_bytes(result.stderr)
        require(result.returncode in (0, 3), (case, result.stderr))
    require(json.loads((path / "command.json").read_bytes()) == command, case)
    subprocess.run(
        [sys.executable, "-B", REPLAY, folder, "--larch3", binary],
        check=True,
        timeout=600,
    )
    h = json.loads((folder / "RESULT.json").read_text())
    events = [json.loads(e) for e in (folder / "LEDGER.jsonl").read_text().splitlines()]
    coord = [e for e in events if e["event"] == "coordinate"]
    require(len(coord) == int(paired), case)
    start = folder / "grammar-000000"
    require(sha((start / "witness.pb").read_bytes()) == sha(donor.read_bytes()), case)
    commits = [e for e in events if e["event"] == "commit"]
    paid = account(folder, events, commits, h)
    cost = h.get("coordinate_work", 0)
    require(
        cost == sum(e["work"] for e in coord)
        and commits[-1]["jobs"] == 4
        and commits[-1]["total"] == h["best_checked"]["TOTAL"],
        case,
    )
    enter = [e for e in commits if e["reason"] != "search"]
    require(len(enter) == (3 if paired else 1), case)
    return {
        "admission": enter[-1]["total"],
        "accepted": sum(e["accepted"] for e in enter),
        "work": paid[-1] + cost,
        "case": case,
        "arm": path.name,
        "binary": sha(binary.read_bytes()),
        "source": sha(source.read_bytes()),
        "seed_tree": sha(donor.read_bytes()),
        "searches": h["searches"],
        "stop": h["stop"],
        "changes": coord[0]["changes"] if paired else 0,
        "shared": coord[0]["shared"] if paired else 0,
        "debt": sum(coord[0]["literal" + i] - coord[0]["free" + i] for i in "01")
        if paired
        else 0,
        "start": json.loads((start / "RESULT.json").read_text())["terminal_chart"][
            "score"
        ]["TOTAL"],
        "score": h["best_checked"]["TOTAL"],
        "lower": h["lower_bound"],
        "coordinate": h.get("coordinate_work", 0),
        "profile": h["profile_work"],
        "proof": h["fresh_proof_work"] + h["fresh_verify_work"],
        "wall_ns": h["wall_ns"],
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("binary", type=Path)
    cli.add_argument("history", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--jobs", type=int, default=2)
    a = cli.parse_args()
    with ThreadPoolExecutor(a.jobs) as pool:
        tasks = [
            pool.submit(
                run,
                a.binary.resolve(),
                a.history.resolve(),
                a.out.resolve(),
                case,
                arm,
                a.check,
            )
            for case in sources(a.history, "history")
            for arm in (False, True)
        ]
        rows = [f.result() for f in tasks]
    if not a.check:
        table(a.out / "scores.tsv", rows)
    else:
        from construct_records import tab

        require(
            tab((a.out / "scores.tsv").read_bytes())
            == [
                {k: str(v) if v is not None else "" for k, v in row.items()}
                for row in rows
            ],
            "historical score drift",
        )
