"""Append extra, unselected weighted claims to an existing proof and challenge one."""

import argparse
import json
import re
import subprocess
from pathlib import Path

import construct_records_bank as banks
import numpy as np
import reach_records as rr
from alternatives_cover import require


def audit(a):
    rows = {}
    for path in a.menus:
        menu = json.loads(path.read_text())
        for row, debit in menu:
            key = tuple(row)
            require(rows.setdefault(key, debit) == debit, "inconsistent menu value")
        print(path.name, "size", len(menu), "union", len(rows), flush=True)
        for points in a.points:
            panel = banks.decode(points.read_bytes(), b"POINTS2")
            require(
                panel.shape[1] == 1441 and (panel[:, :667].sum(axis=1) == 250).all(),
                "challenge dimensions or score",
            )
            gap = np.vstack([panel[:, key].sum(axis=1) - v for key, v in menu])
            print(
                points.name,
                len(panel),
                "hit",
                sum(gap.min(axis=0) < 0),
                "rows",
                sum(gap.min(axis=1) < 0),
                flush=True,
            )
    raw = (a.base / "proof.txt").read_text()
    n = int(re.search(r" weight_rows=(\d+) ", raw).group(1))
    requests = [("checked-0", rows, False)]
    mutated = dict(rows)
    mutated[next(iter(mutated))] += 1
    requests.append(("checked-1", mutated, True))
    if a.challenger is not None:
        panel = banks.decode(a.challenger.read_bytes(), b"POINTS2")
        candidates = []
        for h in json.loads((a.work / "wide-chart.json").read_text()):
            count = int(sum(panel[:, h["sites"]].sum(axis=1) <= h["debit"]))
            if count:
                candidates.append(h)
                print("unresolved", h["row"], count, h, flush=True)
        require(len(candidates) == 1, "expected a single unresolved challenge")
        h = candidates[0]
        requests.append(("unresolved", {tuple(h["sites"]): h["debit"] + 1}, True))
    for label, updated, reject in requests:
        output = a.work / label
        output.mkdir()
        proof = rr.attach_weights(raw, updated, n)
        (output / "proof.txt").write_text(proof)
        for f in ("source.pb", "verify.l3"):
            (output / f).write_bytes((a.base / f).read_bytes())
        p = subprocess.run(
            [
                a.binary.resolve(),
                "--script-mode",
                "submission",
                "--script",
                "verify.l3",
            ],
            text=True,
            check=False,
            cwd=output,
            capture_output=True,
            timeout=500,
        )
        log = p.stdout + p.stderr
        (output / "verify.log").write_text(log)
        print(label, p.returncode, log, flush=True)
        if reject:
            require(
                p.returncode
                and "accepted=0 code=6" in log
                and "weighted projection goal did not replay" in log,
                "mutation should fail",
            )
        else:
            require(
                not p.returncode and "accepted=1" in log and "lower_bound=625 " in log,
                "replay failed",
            )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("base", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--menus", nargs="+", type=Path, required=True)
    parser.add_argument("--points", nargs="*", type=Path, default=[])
    parser.add_argument("--challenger", type=Path)
    audit(parser.parse_args())
