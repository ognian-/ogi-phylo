"""Reject tampering, invalid growth requests and an interrupted price screen."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
from shutil import copytree
import subprocess
from tempfile import TemporaryDirectory

from grammar import PUBLICATION
from optimal import check


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tool", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    folder = Path(__file__).parent
    request = PUBLICATION / "A15-B15/d10-transfer-focus.tsv"
    priority = "654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2"
    cases = [
        ("screen", "", "canonical replay differs"),
        ("joint", "", "canonical replay differs"),
        ("limit", "box\tgrow\tpriority\n22\t33\t-\n", "growth limit"),
        ("bundle", "box\tgrow\tbundle\tpriority\n22\t1\t0\t-\n", "bundle limits"),
        ("budget", "", "work"),
    ]

    def trial(task):
        name, text, expected = task
        with TemporaryDirectory(prefix="signed-transfer-") as directory:
            result = Path(directory) / "result"
            file = request
            step = "produce"
            env = dict(os.environ)
            if text:
                file = result.parent / "request.tsv"
                file.write_text(text)
            elif name == "budget":
                env["A14_WORK"] = "4100000000"
            else:
                step = "verify"
                copytree(args.run / "focus", result)
                proof = result / f"transfer-{name}.tsv"
                lines = proof.read_text().splitlines()
                fields = lines[1].split("\t")
                i = lines[0].split("\t").index("numerator")
                fields[i] = str(int(fields[i]) + 1)
                lines[1] = "\t".join(fields)
                proof.write_text("\n".join(lines) + "\n")
            run = subprocess.run([folder / "a14_case.sh", args.tool, "d10", step, result,
                                  "--transfer", file, "--priority", priority],
                                 check=False, env=env, capture_output=True, text=True)
            check(run.returncode > 0 and result.exists() == (step == "verify") and
                  not list(result.parent.glob("result.tmp.*")), f"{name} produced output or crashed")
            reports = [json.loads(row) for row in (run.stderr + run.stdout).splitlines() if row.startswith("{")]
            check(len(reports) == 1 and not reports[0]["complete"] and expected in reports[0]["error"], name)
            return name, reports[0]["error"]

    with ThreadPoolExecutor(args.jobs) as executor:
        for name, result in executor.map(trial, cases):
            print(name, result, flush=True)


if __name__ == "__main__":
    main()
