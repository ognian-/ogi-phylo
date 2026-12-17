"""Append extra occurrence rows and price integral witness replacement."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import decode, wire
from cursors_dual_search import expand
from turns_branch import load, payload, save


def grade(b, panels, base):
    pts = []
    seen = set()
    grade = {}
    for path in panels:
        x = decode(path.read_bytes(), b"POINTS2")
        require(np.all(b.objective(x) == 627), "challenge target")
        fail = np.concatenate(
            [
                np.count_nonzero(b.evaluate(x[i : i + 8]) < 0, axis=0)
                for i in range(0, len(x), 8)
            ]
        )
        grade[path.name] = {"sha": sha(path.read_bytes()), "misses": fail.tolist()}
        print("grade", path.name, len(x), int((fail == 0).sum()), flush=True)
        for record in x[fail == 0]:
            key = record[:667].tobytes()
            if key not in seen:
                pts.append(record)
                seen.add(key)
    base.with_suffix(".grade").write_bytes(encode(grade))
    for j in range(0, len(pts), 64):
        base.with_suffix(f".{j // 64}.points" if j else ".points").write_bytes(
            wire(np.stack(pts[j : j + 64]))
        )
    return len(pts)


def extend(a):
    parent, d = load(a.prefix)
    n = len(parent.rhs)
    prior = json.loads(a.prefix.with_suffix(".info").read_bytes())["prior"]
    previous = json.loads(a.prefix.with_suffix(".extra").read_bytes())
    require(len(previous) + prior == n, "bank cursor")
    labels = []
    seen = {(min(t[0], t[1]), max(t[0], t[1]), t[2]) for t in previous if len(t) == 7}
    for path in a.pairs:
        for record in json.loads(path.read_bytes()):
            i, j, bonus, p, q, u, v = record
            key = min(i, j), max(i, j), bonus
            if key in seen:
                continue
            require(
                0 <= i < prior and 0 <= j < prior and i != j and bonus > 0,
                "invalid index",
            )
            for idx, w, support in ((i, p, u), (j, q, v)):
                lo, hi = parent.rows.indptr[idx : idx + 2]
                require(
                    parent.rhs[idx] == w
                    and parent.rows.indices[lo:hi].tolist() == support
                    and (parent.rows.data[lo:hi] == 1).all(),
                    "operand",
                )
            seen.add(key)
            labels.append(record)
    print("added", len(labels), flush=True)
    b = expand(parent, payload(labels))
    if a.panels:
        grade(b, a.panels, a.out)
    a.out.with_suffix(".extra").write_text(json.dumps(previous + labels))
    a.out.with_suffix(".info").write_bytes(
        encode({"rows": len(b.rhs), "prior": prior, "parent": n, "new": len(labels)})
    )
    save(a.out, b, d)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("pairs", type=Path, nargs="+")
    cli.add_argument("--panels", type=Path, nargs="+")
    extend(cli.parse_args())
