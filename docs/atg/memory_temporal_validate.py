"""Reprice all generated NNIs, including unscreened neighbors, on the new roster."""

import argparse
from pathlib import Path

from frontier_actions import require
from reach_temporal_validate import audit_case, unique
from survive_predict import read_rows


def validate(m):
    directory = m / "temporal/fresh"

    def rows(name, *keys):
        return unique(read_rows(directory / f"{name}.tsv"), "case", *keys)

    cases = rows("cases")
    parents = rows("parents", "parent")
    arcs = rows("arcs", "parent", "split")
    replies = rows("replies", "parent", "split", "reply_split")
    expected = [len(doc) for doc in (cases, parents, arcs, replies)]
    for row in read_rows(m / "policy/roster.tsv"):
        audit_case(row, cases.pop((row["case"],)), parents, arcs, replies)
    require(not any((cases, parents, arcs, replies)), "unreachable entries")
    print("Independent audit passed", expected)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    validate(p.parse_args().m)
