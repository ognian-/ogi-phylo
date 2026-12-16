"""Price, materialize and independently score bounded-window alternatives."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_panel_snapshots import tree
from construct_windows import audit
from frontier_actions import digest, require, table
from survive_predict import read_rows


def inputs(q):
    old = q.parent / "atg-construct.Ds7nvgQZ/natural"
    for r in read_rows(old / "results.tsv"):
        yield r["case"], old / r["case"] / "run/witness.pb", r["witness"]
    for r in read_rows(q / "panel/snapshots.tsv"):
        yield r["case"], Path(r["snapshot"]) / "witness.pb", r["sha256"]
    for r in read_rows(q / "policy/roster.tsv"):
        yield "after-" + r["case"], Path(r["snapshot"]) / "witness.pb", r["literal"]


def run(q, src, tag, output, binary):
    args = [
        binary,
        "joint",
        "--construct-donor",
        src,
        tag,
        output,
        "3000000000",
        "1073741824",
        "240000",
    ]
    p = subprocess.run(args, capture_output=True, check=False, text=True, timeout=300)
    require(p.returncode == 0, (args, p.stderr, p.stdout))
    name, *values = p.stdout.split()
    row = dict(value.split("=", 1) for value in values)
    require(
        name == "construct"
        and len(row) == len(values)
        and (row["status"] == "offered") == output.exists(),
        row,
    )
    row["donor"] = digest(output) if output.exists() else ""
    return row


def measure(q, case, src, sha, check, oracle):
    require(digest(src) == sha, "wrong input")
    _, basis, start, _, _ = tree(src)
    folder = q / "window" / case
    exe = q / "window/install/bin/larch3"
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    records = {}
    for tag in ("window", "larger", "shift", "neutral"):
        path = folder / (tag + ".pb")
        with TemporaryDirectory() as tmp:
            out = Path(tmp) / path.name if check else path
            r = run(q, src, tag, out, exe)
            require(
                (digest(path) if path.exists() else "") == r["donor"], "donor changed"
            )
        score = int(r["terminal"])
        require(int(r["literal"]) == int(r["start"]) == start and score <= start, r)
        if path.exists():
            _, obs, actual, _, kind = tree(path)
            require(basis == obs and actual == score and kind == "binary", "readback")
            require((score == start) == (tag == "neutral"), "authorization")
        if oracle and tag in ("window", "larger"):
            o = audit(src, 3 if tag == "window" else 4)
            require(
                o["start"] - o["saving"] == score and o["windows"] == int(r["windows"]),
                (case, o, r),
            )
        if tag == "shift":
            require(score <= int(records["window"]["terminal"]), "lost a window")
            require(
                (r["shifted"] == "1") == (score < int(records["window"]["terminal"])),
                "shift flag",
            )
        r.pop("elapsed_ns")
        records[tag] = {"case": case, "mode": tag, "source_sha": sha, **r}
    return records.values()


def run_all(q, check, oracle):
    results = []
    for name, src, sha in inputs(q):
        results.extend(measure(q, name, src, sha, check, oracle))
        print(name, *[r["terminal"] for r in results[-4:]], flush=True)
    dest = q / "window/prices.tsv"
    table(dest, results, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--oracle", action="store_true")
    args = cli.parse_args()
    run_all(args.archive.resolve(), args.check, args.oracle)
