"""Price the remaining distance-three controls at two hidden words."""

import json
from argparse import ArgumentParser
from pathlib import Path

from construct_records import require
from stitches_growth import run
from stitches_growth_grade import chunks

if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prefix", "raw", "lib", "branch", "out"]:
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    ids = json.loads((a.branch / "later.json").read_bytes())["d3"]
    x = chunks(a.branch / "d3")[ids]
    require(len(x) == 9, "cohort")
    file = a.out.with_suffix(".points")
    file.write_text(
        "POINTS2 9 1441\n" + "\n".join(" ".join(map(str, row)) for row in x) + "\n"
    )
    a.points = [file]
    a.mode = 2
    run(a)
