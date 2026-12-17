"""Append triple incidence claims to a pair bank preserving site multiplicities."""

import argparse
import json
from pathlib import Path

from construct_records import encode, require
from cursors_dual_search import expand
from turns_branch import load, save


def triples(a):
    parent, d = load(a.prefix)
    n = len(parent.rhs)
    rows = []
    offers = []
    for path in a.files:
        for cols, cost, r in json.loads(path.read_bytes()):
            require(
                len(cols) == len(cost) == 3
                and len({tuple(t) for t in cols}) == 3
                and all(
                    sorted(set(c)) == c
                    and 1 <= len(c) <= 32
                    and 0 <= min(c) <= max(c) < 667
                    for c in cols
                )
                and all(type(i) is int and i > 0 for i in [*cost, r]),
                "triple extent",
            )
            rows.append((sorted(v for support in cols for v in support), sum(cost) + r))
            offers.append([cols, cost, r])
    b = expand(parent, rows)
    prior = json.loads(a.prefix.with_suffix(".info").read_bytes())["prior"]
    mixed = json.loads(a.prefix.with_suffix(".extra").read_bytes())
    require(len(mixed) + prior == n, "basis")
    out = a.out
    out.with_suffix(".extra").write_text(json.dumps(mixed + offers))
    out.with_suffix(".info").write_bytes(
        encode(
            {"rows": len(b.rhs), "prior": prior, "parent": n, "triples": len(offers)}
        )
    )
    print("triple", len(offers), flush=True)
    save(out, b, d)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("files", type=Path, nargs="+")
    triples(cli.parse_args())
