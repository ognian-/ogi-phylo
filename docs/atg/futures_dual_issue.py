"""Insert verified projection premises into an existing v6 tree with unchanged positive payments."""

import argparse
import re
from pathlib import Path

from alternatives_dual import save
from bundles_integer_audit import audit, replay
from construct_records import history
from foundry_face import digest, require
from futures_dual_union import offers
from reach_records import attach_weights


def augment(source, rows):
    n = int(source.split(" weight_rows=")[1].split()[0])
    weights = {}
    index = {}
    claims = []
    for row in rows:
        parts, costs = ([row[0]], [row[1]]) if len(row) == 2 else row[:2]
        ids = []
        for part, cost in zip(parts, costs, strict=True):
            support = tuple(part)
            require(
                tuple(sorted(set(support))) == support
                and 2 <= len(support) <= 32
                and 0 <= min(support) <= max(support) < 667
                and cost > 0,
                "projection",
            )
            weights[support] = max(weights.get(support, 0), cost)
            ids.append(index.setdefault(support, n + len(index)))
        require(len(set(ids)) == len(parts), "distinct operands")
        if len(parts) == 1:
            claims.append(f"kind=w index={ids[0]} n=0 d=1")
        else:
            require(len(parts) in (2, 3) and row[2] > 0, "bonus")
            code = "r" if len(parts) == 2 else "t"
            a, *b = sorted(ids)
            terms = ",".join(f"{a}:{i}" for i in b)
            claims.append(f"kind={code} index={row[2]} n=0 d=1 terms={terms}")
    require(len(weights) > 0, "offers")
    raw = attach_weights(source, weights, n)
    lines = raw.splitlines(True)
    (begin,) = [i for i, l in enumerate(lines) if l.startswith("topology_certify S ")]
    (end,) = [i for i, l in enumerate(lines) if l.startswith("topology_certify_end S ")]
    h = dict(x.split("=", 1) for x in lines[begin].split()[2:])
    count = int(h["hybrid_rows"])
    require(h["proof_version"] == "6" and h["lower_bound"] == "628", "prior")
    start = end - count
    pos = next(
        i
        for i in range(start, end)
        if " kind=g " in lines[i] or " kind=split " in lines[i]
    )
    offset = pos - start
    delta = len(claims)
    for i in range(pos, end):
        lines[i] = lines[i].replace(
            f"ordinal={i - start} ", f"ordinal={i - start + delta} ", 1
        )
        if " kind=leaf " in lines[i]:
            lines[i] = shift(lines[i], offset, delta)
    lines[pos:pos] = [
        f"topology_certify_hybrid S ordinal={offset + i} {row}\n"
        for i, row in enumerate(claims)
    ]
    lines[begin] = lines[begin].replace(
        f"hybrid_rows={count} ", f"hybrid_rows={count + delta} "
    )
    return "".join(lines), {
        "first": offset,
        "count": delta,
        "weights": [[index[k], k, c] for k, c in weights.items()],
    }


def shift(line, offset, delta):
    def edit(m):
        i = int(m[1])
        return str(i + (delta if i >= offset else 0)) + ":"

    return re.sub(r"(\d+):", edit, line)


def run(a):
    rows = offers(a.root, a.members)
    base = a.old / "branch/covered"
    out = a.root / a.name
    out.mkdir(exist_ok=False)
    raw, log = augment((base / "proof.txt").read_text(), rows)
    save(out / "index.json", log)
    save(out / "rows.json", rows)
    (out / "proof.txt").write_text(raw)
    (out / "source.pb").write_bytes((base / "source.pb").read_bytes())
    (out / "verify.l3").write_text(history.SCRIPT)
    binary = a.old / "release/final/bin/larch3"
    check = replay(out, binary)
    require(check["receipt"]["lower_bound"] == "628", "native replay")
    save(out / "replay.json", check)
    grade = audit(out / "source.pb", out / "proof.txt")
    require(grade["lower"] == 628, "audit")
    save(out / "audit.json", grade)
    print(
        "admitted",
        log["count"],
        len(log["weights"]),
        digest(out / "proof.txt"),
        flush=True,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("old", type=Path)
    p.add_argument("root", type=Path)
    p.add_argument("name")
    p.add_argument("members", nargs="+")
    run(p.parse_args())
