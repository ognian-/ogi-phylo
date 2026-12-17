"""Append current offers while preserving the previous bank prefix byte-for-byte."""

import argparse
import json
import shutil
from pathlib import Path

from construct_records import encode, require, sha
from stitches_branch_price import claim, expand, menus, read, solve
from turns_branch import load


def extend(prefix, out, files):
    b, d = load(prefix)
    parent = read(prefix.with_suffix(".info"))
    require(
        parent["rows"] == len(b.rhs) and not out.with_suffix(".info").exists(),
        "fresh bank",
    )
    old = prefix.with_suffix(".extra")
    labels = []
    seen = set()
    meta = []
    for f, records in menus(files):
        start = len(b.rhs) + len(labels)
        for rec in records:
            vector, debit = claim(rec)
            key = tuple(vector), debit
            if key not in seen:
                seen.add(key)
                labels.append(rec)
        meta.append(
            {
                "source": str(f),
                "sha256": sha(f.read_bytes()),
                "read": len(records),
                "start": start,
                "end": len(b.rhs) + len(labels),
            }
        )
    require(labels, "empty addition")
    paired = out.with_suffix(".extra")
    shutil.copyfile(old, paired)
    with paired.open("r+b") as fp:
        fp.seek(-1, 2)
        require(fp.read() == b"]", "array")
        fp.seek(-1, 2)
        fp.write(b"," + json.dumps(labels).encode()[1:])
    new = expand(b, [claim(r) for r in labels])
    amount, paid = solve(new, d, out)
    for m in meta:
        j = slice(m["start"], m["end"])
        gap = new.rhs[j] - new.rows[j] @ d["x"]
        m["LP_hits"] = int((gap > 1e-6).sum())
        m["max_gap"] = float(gap.max(initial=0))
        m["paid"] = int(((paid >= j.start) & (paid < j.stop)).sum())
    info = {
        "prior": parent["prior"],
        "parent": len(b.rhs),
        "rows": len(new.rhs),
        "new": len(labels),
        "menus": meta,
        "objective": amount,
        "paid": len(paid),
        "new_paid": int((paid >= len(b.rhs)).sum()),
    }
    out.with_suffix(".info").write_bytes(encode(info))
    print(info, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("menus", type=Path, nargs="+")
    a = cli.parse_args()
    extend(a.prefix, a.out, a.menus)
