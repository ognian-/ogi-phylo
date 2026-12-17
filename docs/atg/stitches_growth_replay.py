"""Issue all selected h rows at zero price in a standalone replay control."""

import argparse
import json
import subprocess
from pathlib import Path

from construct_records import require
from reach_records import attach_weights


def issue(base, claims):
    n = int(base.split(" weight_rows=")[1].split()[0])
    rows = {}
    positions = {}
    labels = []
    for s, b, subset, W in claims:
        key = tuple(s)
        require(rows.setdefault(key, b) == b, "support debit disagreement")
        row = positions.setdefault(key, n + len(positions))
        terms = ",".join(f"{row}:{i + 1}" for i in subset)
        labels.append((terms, W))
    lines = attach_weights(base, rows, n).splitlines(keepends=True)
    end = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify_end S ")
    )
    count = int(base.split(" hybrid_rows=")[1].split()[0])
    start = end - count
    pos = next((i for i in range(start, end) if " kind=g " in lines[i]), end)
    for i in range(pos, end):
        lines[i] = lines[i].replace(
            f"ordinal={i - start} ", f"ordinal={i - start + len(labels)} "
        )
    lines[1] = lines[1].replace(
        f"hybrid_rows={count} ", f"hybrid_rows={count + len(labels)} "
    )
    lines[pos:pos] = [
        f"topology_certify_hybrid S ordinal={i} kind=h index={w} n=0 d=1 terms={terms}\n"
        for i, (terms, w) in enumerate(labels, pos - start)
    ]
    return "".join(lines)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["binary", "prior", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    a = cli.parse_args()
    claims = [r for p in a.menus for r in json.loads(p.read_bytes())]
    a.out.mkdir()
    for name in ["source.pb", "verify.l3"]:
        (a.out / name).write_bytes((a.prior / name).read_bytes())
    (a.out / "proof.txt").write_text(issue((a.prior / "proof.txt").read_text(), claims))
    result = subprocess.run(
        [a.binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=a.out,
        capture_output=True,
        check=False,
    )
    (a.out / "verify.log").write_bytes(result.stdout + result.stderr)
    print(len(claims), result.returncode, result.stdout.decode(), flush=True)
    require(result.returncode == 0 and b"accepted=1" in result.stdout, "replay")
