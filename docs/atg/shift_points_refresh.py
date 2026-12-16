"""Continue native expansion from the 73-offer d1 checkpoint with refreshed prices."""

import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from time import monotonic

import numpy as np
import shift_points as study
import shift_points_learn as learn
from construct_records import encode, history, inputs, require, sha
from construct_records_run import CAPS, GROUPS, WIDTH, parse
from response_proof import audit


def run(args):
    record = next(s for s in inputs(study.c.ROOT) if s["case"] == "d1")
    previous = args.fixtures / "release/pool.old.73.all"
    result = json.loads((previous / "result.json").read_bytes())
    require(
        result["stats"]["lower"] == 11007 and result["replay"]["lower"] == 11007,
        "failed baseline",
    )
    owner = previous
    threshold = 11007
    incoming = study.banks.decode(
        (args.fixtures / "d1/stop.txt").read_bytes(), b"POINTS2"
    )
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        *map(str, (WIDTH, GROUPS, 1, *CAPS)),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "base.txt",
        "--converge",
        "--points",
        "points.txt",
    ]
    for i in range(args.rounds):
        tag = f"round-{i}"
        folder = args.out / tag
        bank = study.banks.load(previous / "bank.txt")
        if not args.check:
            folder.mkdir(parents=True)
            panel = study.banks.variants(
                bank, study.banks.groups(bank), incoming, 911239 + i
            )
            (folder / "points.txt").write_bytes(study.banks.wire(panel))
            for f in ("source.pb", "prior.txt"):
                (folder / f).write_bytes((previous / f).read_bytes())
            (folder / "base.txt").write_bytes((previous / "bank.txt").read_bytes())
            start = monotonic()
            p = subprocess.run(
                [args.binary, *cmd],
                cwd=folder,
                capture_output=True,
                timeout=560,
                check=True,
            )
            (folder / "elapsed").write_text(str(monotonic() - start))
            (folder / "stdout").write_bytes(p.stdout)
            (folder / "stderr").write_bytes(p.stderr)
        panel = study.banks.decode((folder / "points.txt").read_bytes(), b"POINTS2")
        require(
            np.array_equal(incoming[0], panel[0])
            and np.all(bank.verify(panel) == threshold),
            "wrong initial prices",
        )
        require(
            (folder / "base.txt").read_bytes() == (previous / "bank.txt").read_bytes(),
            "changed bank",
        )
        stats = parse(folder, record, "first")
        require(stats["status"] == "verified", "unresolved producer")
        advanced = study.banks.load(folder / "bank.txt")
        old = threshold
        if stats["published"]:
            with tempfile.TemporaryDirectory() as d:
                out = Path(d) if args.check else args.out
                (out / "logs").mkdir(exist_ok=True)
                verified = history.verify(
                    args.out,
                    args.binary,
                    out,
                    record,
                    tag,
                    sha((folder / "source.pb").read_bytes()),
                    sha((folder / "proof.txt").read_bytes()),
                )
            independent = audit(folder / "source.pb", folder / "proof.txt")
            require(
                verified["lower"] == independent["lower"] == stats["lower"],
                "bad endpoint",
            )
            if verified["lower"] > threshold:
                threshold = verified["lower"]
                owner = folder
        answer = folder / "answer.txt"
        if not args.check:
            reps, maxima, cons = learn.reduced(advanced, 0, threshold - advanced.base)
            p, diag = learn.solve(
                advanced, 0, threshold, reps, maxima, cons, set(), args.seconds, 0
            )
            (folder / "search.json").write_bytes(encode(diag))
            if p is not None:
                answer.write_bytes(study.banks.wire(p[None, :]))
        value = {
            "case": "d1",
            "step": i,
            "stats": stats,
            "before": old,
            "best": threshold,
            "owner": owner.name,
            "binary": sha(args.binary.read_bytes()),
            "command": cmd,
            "bank": sha((folder / "bank.txt").read_bytes()),
            "points": sha((folder / "points.txt").read_bytes()),
            "refreshed": answer.exists(),
        }
        if not args.check:
            (folder / "result.json").write_bytes(encode(value))
        require(
            (folder / "result.json").read_bytes() == encode(value), "changed result"
        )
        print(
            tag,
            stats["bank_rows"],
            stats["point_eliminated"],
            stats["lower"],
            threshold,
            stats["work"],
            answer.exists(),
            flush=True,
        )
        if not answer.exists():
            break
        incoming = study.banks.decode(answer.read_bytes(), b"POINTS2")
        require(np.all(advanced.verify(incoming) == threshold), "incorrect replacement")
        previous = folder


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("fixtures", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--rounds", type=int, default=3)
    cli.add_argument("--seconds", type=float, default=15)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.binary = args.binary.resolve()
    run(args)
