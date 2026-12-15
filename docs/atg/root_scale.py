"""Measure depth and named-cover storage with one invariant site."""

import argparse
import json
import random
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from generate_workloads import integer, message, text


def comb(path, n):
    # Every fork peels off one tip. A random tip order makes a contiguous
    # run representation of rank sets ineffective on most of the path.
    tips = list(range(n))
    random.Random(9191).shuffle(tips)
    with path.open("xb") as file:

        def edge(i, parent, group, child):
            fields = (
                integer(1, i)
                + integer(2, parent)
                + integer(3, group)
                + integer(4, child)
            )
            file.write(message(1, fields))

        edge(0, 0, 0, 1)
        for i in range(1, n):
            edge(2 * i - 1, i, 0, n + tips[i - 1])
            edge(2 * i, i, 1, i + 1 if i + 1 < n else n + tips[i])
        for i in range(2 * n):
            file.write(
                message(2, integer(1, i) + (text(2, f"t{i - n:06}") if i >= n else b""))
            )
        file.write(text(3, "ref") + message(4, b"A"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir()
    print("tips\tpeak_bytes\twork\tgrammar_work")
    for n in (4096, 12000, 50000, 99000):
        output = args.out / f"shuffled-{n}"
        source = output.with_suffix(".pb")
        comb(source, n)
        subprocess.run(
            [
                args.binary,
                "joint",
                "--root-repair",
                "--source",
                source,
                "--out",
                output,
                "--memory-mib",
                "2048",
                "--seconds",
                "60",
            ],
            check=True,
        )
        result = json.loads((output / "RESULT.json").read_bytes())
        if not (
            result["verified"]
            and result["total"] == result["ua"] == 0
            and result["partitions"] == n - 1
            and result["rows"] == 2 * n - 1
            and result["marks"] == 0
            and result["width"] == 1
        ):
            raise ValueError(result)
        print(n, result["peak_bytes"], result["work"], result["grammar_work"], sep="\t")


if __name__ == "__main__":
    main()
