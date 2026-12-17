"""One checked winner, independent production and replay limits, retained evidence."""

import json
import random
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import invoke, replay
from repl import require
from window_cli import REGION, events, fixture


def run(exe, root):
    rng = random.Random(1903)

    def word():
        return bytes(rng.choice(b"ACGT") for _ in range(84))

    src, _, _ = fixture(root, "start", (REGION[0], word(), [word() for _ in range(9)]))

    def trial(tag, steps, *extras, rounds=0, valid=False):
        folder = root / tag
        cmd = [
            exe,
            "joint",
            "--source",
            src,
            "--out",
            folder,
            "--shared-grammar",
            "--unguided",
            "--rounds",
            str(rounds),
            "--online-work",
            "64000000",
            "--online-release",
            "--final-proofs",
            steps,
            *extras,
        ]
        invoke(cmd, root, 3 if valid else 2)
        if not valid:
            require(not folder.exists(), tag)
            return
        summary = json.loads((folder / "RESULT.json").read_text())
        replay(exe, folder, summary)
        require(summary["online_used"] <= 64000000, summary)
        log = events(folder)
        rows = [e for e in log if e["event"] == "proof"]
        require(log[-3:] == rows and len(rows) == 3, rows)
        require([r["verified"] for r in rows] == [False, True, False], rows)
        require(
            summary["lower_bound"] == rows[1]["lower_bound"]
            and summary["proofs"] == [rows[1]["dir"]],
            summary,
        )
        require(summary["fresh_proof_work"] == sum(r["work"] for r in rows), rows)
        require(
            summary["fresh_verify_work"] == sum(r["verify_work"] for r in rows), rows
        )
        require(summary["settings"]["proof_total_work"] == 256001, summary)
        require(summary["settings"]["verify_total_work"] == 2000002, summary)
        require(summary["searches"] == rounds, summary)
        rows[-1]["proof_allowance"] += 1
        (folder / "LEDGER.jsonl").write_text("".join(json.dumps(e) + "\n" for e in log))
        replay(exe, folder, None)

    plan = "1/1,128000/2000000,128000/1"
    trial("only", plan, valid=True)
    trial(
        "after",
        plan,
        "--slice-jobs",
        "1",
        "--paths-after",
        "0",
        "--path-work",
        "1000000",
        rounds=1,
        valid=True,
    )
    trial("conflict", plan, "--proof-work", "128000")
    trial("reserve", plan, "--verify-total-work", "1000000")
    trial("repeat", plan, "--final-proofs", plan)
    trial("size", "20000000/12000001")
    for i, bad in enumerate(
        [
            "1",
            "0/2",
            "01/2",
            "1/1,",
            "1/2/3",
            "10/0",
            "9/9," * 8 + "1/1",
            "1/18446744073709551616",
        ]
    ):
        trial(f"bad-{i}", bad)


if __name__ == "__main__":
    with TemporaryDirectory() as root:
        run(Path(sys.argv[1]).resolve(), Path(root))
