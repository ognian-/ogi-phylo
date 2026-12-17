"""Small regressions and full archived checks for the d10 turnover study."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from turns_branch import payload
from turns_branch_audit import distances
from turns_branch_unique import key


def test_transport():
    x = np.zeros((3, 1441), dtype=np.int64)
    x[:, 1] = [252, 251, 249]
    x[:, 2] = [0, 1, 3]
    x[1, 672] = 1
    assert distances(x, x).tolist() == [[0, 1, 3], [1, 0, 2], [3, 2, 0]]
    assert payload([[0, 1, 2, 3, 4, [0, 1], [1, 2]]]) == [([0, 1, 1, 2], 9)]
    assert key([[[1], [2], [3]], [1, 2, 3], 2]) == key([[[3], [2], [1]], [3, 2, 1], 2])
    assert key([[[1], [2], [3]], [1, 2, 3], 2]) != key([[[3], [2], [1]], [1, 2, 3], 2])


def check(root):
    data = json.loads((root / "pass6.audit").read_bytes())
    require(
        data["checkpoints"]
        == [993406, 1008861, 1013160, 1026978, 1038978, 1042097, 1053600, 1054484],
        "stage indices",
    )
    require(data["site_distinct"] == 93, "unique previous assignments")
    for p, live in [
        ("transfers", [6, 0, 0, 0, 0, 0, 0, 0]),
        ("known", [41, 0, 0, 0, 0, 0, 0, 0]),
        ("broad", [11, 11, 11, 0, 0, 0, 0, 0]),
        ("late", [14, 14, 14, 14, 14, 8, 8, 0]),
        ("final", [24, 24, 24, 24, 24, 24, 24, 0]),
    ]:
        require(data["panels"][p + ".points"]["live"] == live, "roster")
    for s, k, n in [
        ("known", 6, 41),
        ("replacements", 41, 0),
        ("broad", 1, 11),
        ("ring", 11, 0),
        ("late", 1, 14),
        ("final", 14, 24),
    ]:
        records = json.loads((root / (s + ".counts")).read_bytes())
        require(
            len(records) == 3 * k
            and records[-1]["unique"] == n
            and all(
                not row["capped"] and row["start"] == i // 3 and row["d"] == i % 3
                for i, row in enumerate(records)
            ),
            "incomplete transfer",
        )
    require(
        min(data["panels"]["broad.points"]["earlier_nearest"][1]) == 8,
        "coarse distance",
    )
    require(
        min(data["panels"]["late.points"]["earlier_nearest"][2]) == 5, "late distance"
    )
    print("checked transfer accounting, 8 checkpoints and 5 exact rosters")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    test_transport()
    check(cli.parse_args().root)
