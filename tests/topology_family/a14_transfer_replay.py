"""Reject tampered receipts and check that budget stops leave no result directory."""

import argparse
import json
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from grammar import PUBLICATION
from optimal import check


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tool", type=Path)
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    folder = Path(__file__).parent
    request = PUBLICATION / "strassen/d10-transfer.tsv"
    priority = "654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2"
    frozen = request.read_text().splitlines()
    dual = next(i for i, line in enumerate(frozen) if "\tdual\t" in line)
    tests = [
        ("empty-primal", 1, 6, "-", "infeasible primal"),
        ("wrong-question", 2, 1, "362/4", "wrong transfer question"),
        ("wrong-scale", 1, 5, "1", "invalid transfer witness"),
        ("overdrawn-dual", dual, 6, "104=999999999", "capacity exceeded"),
        ("wrong-total", dual, 4, "62800000000", "wrong transfer objective"),
        ("resource-stop", None, None, None, ""),
    ]

    def trial(task):
        name, i, j, changed, expected = task
        with TemporaryDirectory(prefix="transfer-") as tmp:
            out = Path(tmp) / "result"
            modified = Path(tmp) / "request.tsv"
            rows = frozen.copy()
            env = dict(os.environ)
            if i is not None:
                fields = rows[i].split("\t")
                fields[j] = changed
                rows[i] = "\t".join(fields)
            else:
                env["A14_WORK"] = "3758500000"
            modified.write_text("\n".join(rows) + "\n")
            run = subprocess.run([folder / "a14_case.sh", args.tool, "d10", "produce", out,
                                  "--transfer", modified, "--priority", priority],
                                 check=False, env=env, capture_output=True, text=True)
            check(run.returncode > 0 and not out.exists() and not list(out.parent.glob("result.tmp.*")),
                  f"{name} produced output or crashed")
            reports = [json.loads(row) for row in (run.stderr + run.stdout).splitlines() if row.startswith("{")]
            check(len(reports) == 1 and not reports[0]["complete"] and expected in reports[0]["error"], name)
            if i is None:
                check("work" in reports[0]["error"], "other stop")
            return name, reports[0]["error"]

    with ThreadPoolExecutor(args.jobs) as executor:
        for name, result in executor.map(trial, tests):
            print(name, result, flush=True)


if __name__ == "__main__":
    main()
