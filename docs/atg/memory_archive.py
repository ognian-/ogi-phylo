"""Combine historical all-tip supports into a DORMANT1 file.

    python -B docs/atg/memory_archive.py OUT SITES INPUT [INPUT ...]

Accept native BANK1, MARGINS1 and DORMANT1, plus JSON arrays of
[zero_based_columns, debit]. For BANK1 take just the explicit P 5 diversity
recipes. Keep original banks and history files separately for provenance.
Never copy the archived debit or a price into the candidate stream.
"""

import argparse
import json
import math
import struct
from dataclasses import dataclass
from pathlib import Path


def check(ok, text):
    if not ok:
        raise ValueError(text)


@dataclass(frozen=True)
class Margin:
    ordinal: int
    debit: int
    active: int
    selected: int
    hits: int
    price: float
    sites: tuple[int, ...]
    signed: tuple[int, ...]


def margins(path):
    head, *lines = path.read_text().splitlines()
    tag, *values = head.split()
    sites, n, k, viable, converged = map(int, values)
    check(
        tag == "MARGINS1"
        and len(lines) == n
        and 0 <= k <= 64
        and 0 <= viable < 1 << k
        and converged in (0, 1),
        "history header",
    )
    rows = {}
    prev = -1
    for line in lines:
        tag, *values = line.split()
        ordinal, rhs, active, selected, hits, bits, width, *rest = map(int, values)
        key = tuple(rest[:width])
        signed = tuple(rest[width:])
        price = struct.unpack(">d", bits.to_bytes(8, "big"))[0]
        check(
            tag == "R"
            and ordinal > prev
            and 2 <= width <= 32
            and len(signed) == k
            and len(key) == width,
            "history width/ordinal",
        )
        check(
            1 <= key[0] <= key[-1] <= sites
            and tuple(sorted(set(key))) == key
            and key not in rows,
            "history site key",
        )
        check(
            active in (0, 1)
            and selected in (0, 1)
            and not (active and selected)
            and math.isfinite(price)
            and rhs >= 0,
            "history flags",
        )
        check(
            hits == viable & sum((v > 0) << i for i, v in enumerate(signed)),
            "history hit mask",
        )
        rows[key] = Margin(ordinal, rhs, active, selected, hits, price, key, signed)
        prev = ordinal
    return sites, k, viable, converged, rows


def supports(path, sites):
    raw = path.read_bytes()
    if raw.lstrip().startswith(b"["):
        for js, _ in json.loads(raw):
            yield tuple(sorted(j + 1 for j in js))
        return
    header, *body = raw.splitlines()
    tag, dimension, *values = header.split()
    check(int(dimension) == sites, "incompatible site coordinates")
    if tag == b"BANK1":
        _, _, n, k = map(int, values)
        check(len(body) == 2 * (n + k), "bank dimensions")
        for line in body[n + k : 2 * n + k]:
            tag, kind, _, width, *terms = line.split()
            check(tag == b"P" and len(terms) == 2 * int(width), "bank primitive")
            if int(kind) == 5:
                check(set(terms[1::2]) == {b"1"}, "diversity coefficients")
                yield tuple(map(int, terms[::2]))
    elif tag == b"DORMANT1":
        check(len(values) == 1 and int(values[0]) == len(body), "archive count")
        for line in body:
            width, *key = map(int, line.split())
            check(width == len(key), "archive width")
            yield tuple(key)
    elif tag == b"MARGINS1":
        yield from margins(path)[-1]
    else:
        raise ValueError(f"unknown format for {path}")


def encode(sites, rows):
    check(0 < len(rows) <= 1000000, "empty archive or too many rows")
    lines = [f"DORMANT1 {sites} {len(rows)}"]
    for row in rows:
        check(
            2 <= len(row) <= 32
            and tuple(sorted(set(row))) == row
            and 1 <= row[0] <= row[-1] <= sites,
            "invalid sorted site set",
        )
        lines.append(" ".join(map(str, (len(row), *row))))
    raw = ("\n".join(lines) + "\n").encode()
    check(len(raw) <= 64 << 20, "archive larger than 64 MiB")
    return raw


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("output", type=Path)
    cli.add_argument("sites", type=int)
    cli.add_argument("inputs", nargs="+", type=Path)
    cli.add_argument("--keep-duplicates", action="store_true")
    args = cli.parse_args()
    rows = [row for path in args.inputs for row in supports(path, args.sites)]
    if not args.keep_duplicates:
        rows = list(dict.fromkeys(rows))
    data = encode(args.sites, rows)
    with args.output.open("xb") as stream:
        stream.write(data)
    print(len(rows), "rows", len(data), "bytes")
