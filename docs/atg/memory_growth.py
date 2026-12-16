"""Run native all-terminal pricing from the pre-discovery banks and grade the results."""

import argparse
import json
import shutil
import subprocess
from collections import Counter
from pathlib import Path
from time import monotonic

import reach_records as rr
from construct_records import encode, require, sha, tab

REACH = "atg-reach.AOhb4FEy"
LANES = {
    "d2": (48, 32, 169),
    "d8": (28, 32, 340),
    "d10": (24, 32, 180),
    "d6": (24, 32, 300),
}
WORK = 160_000_000_000
MEMORY = 4 << 30
MILLIS = 440_000


def startup(study, name):
    folder = study.parent / rr.SHIFT / "records" / name
    bank = folder / "expanded/bank.txt"
    if name == "d8":
        bank = study.parent / REACH / "records/tie/d8/staged.txt"
        rr.read(bank, rr.STAGED)
    return folder / "inputs", bank


def stats(folder):
    lines = (folder / "stdout").read_text().split()
    require(lines and lines[0] == "widen", str(folder))
    return {
        k: int(v) if v.isdigit() else v for k, v in (t.split("=", 1) for t in lines[1:])
    }


def execute(study, exe, trial, name, args):
    target = study / "growth" / trial / name
    source, bank = startup(study, name)
    points = source / "points.txt"
    if args.input:
        bank = args.input
    if args.points:
        points = args.points
    target.mkdir(parents=True)
    for path in [source / "source.pb", source / "prior.txt", points, bank]:
        dest = target / (
            "base.txt"
            if path == bank
            else "points.txt"
            if path == points
            else path.name
        )
        shutil.copyfile(path, dest)
    passes, width, starts = LANES[name]
    lane = args.lane
    profile = [args.passes or passes, args.width or width, args.starts or starts]
    if lane == "growth":
        profile.append(args.seed)
    opts = ["--" + lane, *map(str, profile)] if lane != "none" else []
    if args.coupled:
        opts = [
            "--modular",
            "12",
            "16",
            "--parity",
            "12",
            "16",
            "--separate-projections",
            "12",
            "64",
            *opts,
        ]
    elif args.parity:
        opts = ["--parity", "4", "16", *opts]
    if args.carry:
        opts.append("--carry")
    if args.devex:
        opts.append("--devex")
    if args.pivots:
        opts.extend(["--pivots", str(args.pivots)])
    command = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        str(WORK),
        str(MEMORY),
        str(MILLIS),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "base.txt",
        *opts,
        "--converge",
        "--points",
        "points.txt",
    ]
    pins = {path.name: sha(path.read_bytes()) for path in target.iterdir()}
    data = {
        "binary": sha(exe.read_bytes()),
        "command": command,
        "input": pins,
        "case": name,
        "trial": trial,
    }
    (target / "command.json").write_bytes(encode(data))
    print("start", name, trial, *opts, flush=True)
    start = monotonic()
    process = subprocess.run(
        [exe, *command], cwd=target, capture_output=True, timeout=560, check=False
    )
    data.update(elapsed=monotonic() - start, returncode=process.returncode)
    (target / "stdout").write_bytes(process.stdout)
    (target / "stderr").write_bytes(process.stderr)
    (target / "outcome.json").write_bytes(encode(data))
    require(process.returncode == 0, process.stderr)
    print(
        "done",
        name,
        trial,
        round(data["elapsed"], 2),
        process.stdout.decode().strip(),
        flush=True,
    )


def census(path, source, exact):
    """Check all the growth rows, including proposals at zero final mass."""
    codes = rr.columns(*rr.data(source))
    lines = path.read_bytes().splitlines()
    n = sum(map(int, lines[0].split()[-2:]))
    require(len(lines) == 2 * n + 1, "bank length")
    widths = Counter()
    for i, recipe in enumerate(lines[n + 1 :]):
        if not recipe.startswith(b"P 5 "):
            continue
        _, _, debit, width, *labels = recipe.split()
        columns = tuple(int(j) - 1 for j in labels[::2])
        require(
            len(columns) == int(width)
            and set(labels[1::2]) == {b"1"}
            and len(labels) == 2 * len(columns),
            "labels",
        )
        score = rr.debit(codes, columns)
        require(
            score >= int(debit) > 0 and (not exact or int(debit) == score),
            "wrong tuple charge",
        )
        require(
            lines[i + 1].decode() == rr.record(dict.fromkeys(columns, 1), int(debit)),
            "matrix mismatch",
        )
        widths[len(columns)] += 1
    return dict(widths)


def audit(study, exe, trial, name, args):
    root = study / "growth" / trial
    folder = root / name
    data = json.loads((folder / "outcome.json").read_bytes())
    for key, pin in data["input"].items():
        rr.read(folder / key, pin)
    s = stats(folder)
    require(
        data["returncode"] == 0
        and s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
        <= WORK
        and s["peak_bytes"] <= MEMORY,
        "work ledger",
    )
    require(
        "--warm" not in data["command"]
        and s["status"] == "verified"
        and s["bank_published"] == 1,
        "native result",
    )
    source = folder / "source.pb"
    origins, _ = startup(study, name)
    require(source.read_bytes() == (origins / "source.pb").read_bytes(), "basis")
    spec = next(
        r
        for r in tab(Path(__file__).with_name("reach_intervals.tsv").read_bytes())
        if r["case"] == name
    )
    check = {
        "case": name,
        "trial": trial,
        "binary": sha(exe.read_bytes()),
        "bank": sha((folder / "bank.txt").read_bytes()),
        "prior_record": int(spec["lower"]),
        "reported": s["lower"],
    }
    check["widths"] = census(
        folder / "bank.txt", source, "--diversity" not in data["command"]
    )
    proof = folder / "proof.txt"
    require(proof.exists() == bool(s["published"]), "publication")
    (root / "logs").mkdir(exist_ok=True)
    if s["published"]:
        result = rr.history.verify(
            root,
            exe,
            root,
            spec,
            name,
            sha(source.read_bytes()),
            sha(proof.read_bytes()),
        )
        verified = rr.response_proof.audit(source, proof)
        require(
            result["lower"] == verified["lower"] == s["lower"] > s["prior"],
            "proof replay",
        )
        check.update(receipt=result, audit=verified)
    else:
        require(s["lower"] == s["prior"], "missed record")
    (folder / "checked.json").write_bytes(encode(check))
    print(
        name,
        trial,
        "checked",
        s["lower"],
        "work",
        s["work"],
        "raw",
        s["pack_n"],
        s["pack_d"],
        "counted projections",
        sum(check["widths"].values()),
        flush=True,
    )


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("trial")
    cli.add_argument("names", nargs="+", choices=list(LANES))
    cli.add_argument(
        "--lane", choices=["growth", "diversity", "none"], default="growth"
    )
    cli.add_argument("--input", type=Path)
    cli.add_argument("--points", type=Path)
    cli.add_argument("--seed", type=int, default=0)
    cli.add_argument("--passes", type=int)
    cli.add_argument("--width", type=int)
    cli.add_argument("--starts", type=int)
    cli.add_argument("--no-carry", dest="carry", action="store_false")
    cli.add_argument("--audit", action="store_true")
    cli.add_argument("--pivots", type=int)
    cli.add_argument("--coupled", action="store_true")
    cli.add_argument("--parity", action="store_true")
    cli.add_argument("--devex", action="store_true")
    args = cli.parse_args()
    for name in args.names:
        fn = audit if args.audit else execute
        fn(args.study.resolve(), args.binary.resolve(), args.trial, name, args)


if __name__ == "__main__":
    main()
