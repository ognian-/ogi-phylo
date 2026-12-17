"""Publish verified rank-indexed center candidates from operand identifiers."""

import argparse
import json
from collections import Counter
from pathlib import Path

from construct_records import require
from repairs_triple_data import Bank
from stitches_triple_audit import blocked


def label(b, items):
    out = []
    for ids, ranks in items:
        require(len(ids) == 3 and min(ranks) == 1, "exposed one-unit center price")
        index = sum(ranks)
        require(blocked(*[b.labels[k].tolist() for k in ids]) == index, "reference")
        out.append(b.offer(ids, index) + ["f"])
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("indices", type=Path)
    cli.add_argument("out", type=Path)
    a = cli.parse_args()
    b = Bank(a.base)
    rows = label(b, json.loads(a.indices.read_text()))
    print("ranks", Counter(z[2] for z in rows))
    a.out.write_text(json.dumps(rows))
