"""Append supplemental pair premises at zero price, with a native replay."""

import argparse
import json
import subprocess
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_growth_cover import minimum
from reach_records import attach_weights


def append(base, pairs):
    n = int(base.split(" weight_rows=")[1].split()[0])
    rows = {}
    indices = {}
    labels = []
    for l, r, k, L, R, X, Y in pairs:
        refs = []
        for debit, cols in ((L, X), (R, Y)):
            key = tuple(cols)
            require(
                key == tuple(sorted(set(cols)))
                and 2 <= len(key) <= 32
                and 0 <= min(key) <= max(key) < 667
                and debit > 0,
                "projection",
            )
            require(rows.setdefault(key, debit) == debit, "inconsistent price")
            refs.append(indices.setdefault(key, n + len(indices)))
        require(refs[0] != refs[1] and k > 0 and l != r, "cycle")
        labels.append([k, *sorted(refs)])
    text = attach_weights(base, rows, n)
    lines = text.splitlines(keepends=True)
    end = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify_end S ")
    )
    count = int(text.split(" hybrid_rows=")[1].split()[0])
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
        f"topology_certify_hybrid S ordinal={i} kind=r index={k} n=0 d=1 terms={l}:{r}\n"
        for i, (k, l, r) in enumerate(labels, pos - start)
    ]
    return "".join(lines)


def grade(pairs, pts):
    require(np.all(pts[:, :667].sum(axis=1) == 252), "expected score 627")
    hit = np.vstack(
        [
            pts[:, X].sum(axis=1) + pts[:, Y].sum(axis=1) < k + L + R
            for l, r, k, L, R, X, Y in pairs
        ]
    )
    return hit


def verify(binary, source, out, pairs):
    out.mkdir()
    text = append((source / "proof.txt").read_text(), pairs)
    (out / "proof.txt").write_text(text)
    (out / "claims.extra").write_text(json.dumps(pairs))
    for f in ("source.pb", "verify.l3"):
        (out / f).write_bytes((source / f).read_bytes())
    p = subprocess.run(
        [binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=out,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    (out / "verify.log").write_bytes(p.stdout)
    print(p.stdout.decode(), flush=True)
    require(
        p.returncode == 0
        and b"accepted=1" in p.stdout
        and b"lower_bound=627 " in p.stdout,
        "native rejection",
    )


def main(a):
    rows = json.loads(a.pairs.read_text())
    for i, path in enumerate(a.points):
        pts = decode(path.read_bytes(), b"POINTS2")
        hit = grade(rows, pts)
        print(
            path.name,
            "survive",
            len(pts) - hit.any(axis=0).sum(),
            np.flatnonzero(~hit.any(axis=0)).tolist(),
            "count",
            len(pts),
            flush=True,
        )
        if i == 0:
            profiles = {
                int.from_bytes(bits.tobytes(), "little"): j
                for j, bits in enumerate(np.packbits(hit, axis=1, bitorder="little"))
            }
            masks = minimum(
                profiles,
                int.from_bytes(
                    np.packbits(hit.any(axis=0), bitorder="little").tobytes(), "little"
                ),
            )
            selected = [profiles[k] for k in masks]
            print("minimum", len(selected), selected, flush=True)
    if a.out:
        verify(
            a.binary,
            a.source,
            a.out,
            [rows[j] for j in selected] if a.minimum else rows,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("pairs", type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    for name in ["out", "source", "binary"]:
        cli.add_argument("--" + name, type=Path)
    cli.add_argument("--minimum", action="store_true")
    main(cli.parse_args())
