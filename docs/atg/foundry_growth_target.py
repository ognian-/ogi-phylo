"""Reproduce the exact d7 pooled challenge and cheapest-equivalent pricing."""

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

import construct_records_bank as banks
import numpy as np
import reach_records as rr
from active_growth import PINS as SOURCE
from active_growth_caps import integer_cover
from construct_records import encode, require, sha
from foundry_growth import (
    PINS,
    POINT,
    active_wire,
    decode,
    fit,
    prior,
    read,
    save,
    verify,
    wire,
)


def pool(root, merge):
    origin = prior(root)
    banks_in = (
        (
            "wider",
            "polish",
            "parity",
            "six",
            "probe",
            "bridge",
            "brief",
            "pure",
            "nine",
            "finish",
            "deepen",
        )
        if merge
        else ("wider",)
    )
    cross = json.loads(
        read(
            origin / "cross.json",
            "4e46c1918b919809ff5fd7666a2269920ffe5b82633b8223cde3f4c47f41e47d",
        )
    )
    primitives = []
    cuts = []
    seen = {}
    seen_cuts = {}
    active = set()
    paid = set()
    for tag in banks_in:
        folder = origin / tag
        p, k = decode(read(folder / "bank.txt", PINS.get(tag, cross[tag]["bank"])))
        idx = {
            int(line.split()[1])
            for line in (folder / "compact.txt").read_bytes().splitlines()[1:]
        }
        pos = {}
        for i, row in enumerate(p):
            if row not in seen or tag == "wider":
                seen[row] = len(primitives)
                primitives.append(row)
            j = pos[i] = seen[row]
            if i in idx:
                active.add(j)
        for i, (r, recipe) in enumerate(k):
            code, d, n, *tail = recipe.split()
            pack = sorted(
                (pos[int(j)], v) for j, v in zip(tail[::2], tail[1::2], strict=True)
            )
            data = b" ".join(
                (code, d, n, *(str(j).encode() + b" " + v for j, v in pack))
            )
            row = (r, data)
            if row not in seen_cuts or tag == "wider":
                seen_cuts[row] = len(cuts)
                cuts.append(row)
            if i + len(p) in idx:
                paid.add(seen_cuts[row])
    return primitives, cuts, active, paid


def substitute(codes, x, rows):
    groups = defaultdict(list)
    for j, key in enumerate(codes):
        groups[key].append(j)
    reps = {}
    informative = 0
    for code, group in groups.items():
        if len(code) - max(Counter(code).values()) <= max(code):
            continue
        informative += 1
        if len({x[j] for j in group}) > 1:
            for j in group:
                reps[j] = min(group, key=lambda k: (x[k], k))
    print("groups", informative, "unequal", reps, flush=True)
    tested = 0
    extra = {}
    for i, (_, a) in enumerate(rows):
        if not a.startswith(b"P 5 "):
            continue
        _, _, debit, n, *terms = a.split()
        columns = tuple(int(j) - 1 for j in terms[::2])
        alt = tuple(sorted(reps.get(j, j) for j in columns))
        if alt == columns or len(set(alt)) != len(alt):
            continue
        tested += 1
        if sum(int(x[j]) for j in alt) >= int(debit):
            continue
        require(
            set(terms[1::2]) == {b"1"}
            and rr.debit(codes, columns) == rr.debit(codes, alt) == int(debit),
            "substitution",
        )
        descriptor = b" ".join(
            (b"P", b"5", debit, n, *(f"{j + 1} 1".encode() for j in alt))
        )
        extra[(rr.record(dict.fromkeys(alt, 1), int(debit)).encode(), descriptor)] = i
    print("checked", tested, "rejections", list(extra.values()), flush=True)
    return extra


def run(root, merge, alias, check):
    src = prior(root)
    folder = root / ("pool" if merge else "single") / ("alias" if alias else "plain")
    x = banks.decode(read(src / "joint.txt", POINT), b"POINTS2")
    primitives, cuts, active, paid = pool(root, merge)
    extras = {}
    if alias:
        source = src / "wider" / "source.pb"
        read(source, SOURCE["source.pb"])
        extras = substitute(rr.columns(*rr.data(source)), x[0], primitives)
        active.update(range(len(primitives), len(primitives) + len(extras)))
        primitives.extend(extras)
    raw = wire(primitives, cuts)
    save(folder / "bank.txt", raw, check)
    active.update(len(primitives) + i for i in paid)
    save(folder / "compact.txt", active_wire(raw, active), check)
    bank = banks.load(folder / "bank.txt")
    residual = bank.evaluate(x)[:, 0]
    misses = np.flatnonzero(residual < 0).tolist()
    require(
        misses == list(range(len(primitives) - len(extras), len(primitives)))
        and bank.objective(x).tolist() == [4246],
        "challenge",
    )
    print(folder, len(residual), "misses", misses, flush=True)
    path = folder / "caps.json"
    rec = json.loads(path.read_bytes())["certificate"] if check else fit(bank)
    lo, hi = verify(bank, rec)
    save(
        path,
        encode(
            {
                "certificate": rec,
                "hits": misses,
                "source": list(extras.values()),
                "bank": sha(raw),
                "lo": str(lo),
                "hi": str(hi),
            }
        ),
        check,
    )
    print("range", float(lo), float(hi), flush=True)
    if not check:
        integer_cover(folder, bank, rec["denominator"], rec["prices"])
    if (folder / "integer-cover.txt").exists():
        print(
            "integer",
            bank.verify(
                banks.decode((folder / "integer-cover.txt").read_bytes(), b"POINTS2")
            ),
            flush=True,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--merge", action="store_true")
    cli.add_argument("--alias", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root, args.merge, args.alias, args.check)
