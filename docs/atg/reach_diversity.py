"""Translate counted projection proofs into BANK1 diversity recipes and WARM1."""

import argparse
import json
from collections import Counter
from fractions import Fraction
from pathlib import Path

import construct_points
import construct_records_pack as records
import reach_records as rr
import response_proof
from construct_records import encode, require, sha
from resume_records import history
from resume_records import inputs as historical_inputs

CASES = {"d2": "records/closed", "d8": "records/closed", "d7": "bridge/almost"}


def key(tag, value):
    return json.dumps([tag, value], separators=(",", ":"))


def convert(study, name, check=False, final_d7=False):
    final = final_d7 and name == "d7"
    base = study / ("bridge/done" if final else CASES[name]) / name
    inputs = (
        study / "bridge/d7fromstar"
        if name == "d7"
        else study.parent / rr.SHIFT / "records" / name / "inputs"
    )
    prior = (inputs / "prior.txt").read_bytes()
    first = int(prior.split(b"weight_rows=")[1].split()[0])
    source = inputs / "source.pb"
    require(source.read_bytes() == (base / "source.pb").read_bytes(), "basis mismatch")
    codes = rr.columns(*rr.data(source))
    path = base / "bank.txt"
    raw = path.read_bytes()
    lines = raw.splitlines()
    heading, dimensions = lines[0].split(maxsplit=1)
    sites, cols, floor, primitives, cuts = map(int, dimensions.split())
    n = primitives + cuts
    require(
        heading == b"BANK1" and sites == len(codes) and len(lines) == 2 * n + 1,
        "bank header",
    )
    keys, divisors = records.names(path)
    ids = {}
    changes = []
    for i, (tag, value) in enumerate(keys):
        ids.setdefault(key(*construct_points.describe((tag, value))), i)
        if tag != "w" or value < first:
            continue
        row, rhs, d, count, *cells = lines[i + 1].split()
        columns = tuple(map(int, cells[::2]))
        require(
            row == b"R"
            and d == b"1"
            and len(columns) == int(count) == len(cells[1::2])
            and set(cells[1::2]) == {b"1"},
            "unit weights",
        )
        require(rr.debit(codes, columns) == int(rhs) > 0, "distinct tuple debit")
        require(
            i < primitives
            and lines[i + n + 1].split() == [b"P", b"0", str(value).encode(), b"0"],
            "expected projected weight",
        )
        pairs = [f"{j + 1} 1".encode() for j in columns]
        lines[i + n + 1] = b" ".join([b"P", b"5", rhs, count, *pairs])
        changes.append(value)
    require(
        changes and sorted(changes) == list(range(first, first + len(changes))),
        "incomplete projection range",
    )
    solution = (base / "solution.json").read_bytes()
    obj = json.loads(solution)
    masses = {}
    for tag, value, num, den in obj["terms"]:
        i = ids[key(tag, value)]
        require(i not in masses and num > 0 and den > 0, "invalid mass")
        masses[i] = Fraction(num, den)
    # WARM1 uses the original row weights. The matrix contains integer-scaled rows.
    loads = Counter()
    total = Fraction(floor)
    for i, mass in masses.items():
        row, rhs, d, count, *cells = lines[i + 1].split()
        require(
            row == b"R" and int(d) == divisors[i] > 0 and len(cells) == 2 * int(count),
            "row scale",
        )
        charge = mass / divisors[i]
        total += charge * int(rhs)
        for j, v in zip(cells[::2], cells[1::2], strict=True):
            loads[int(j)] += charge * int(v)
    require(
        all(0 <= j < cols and v <= int(j < sites) for j, v in loads.items()), "overdraw"
    )
    require(total == Fraction(obj["total"]), "exact restart charge")
    entries = [
        f"M {i} {v.numerator} {v.denominator}".encode()
        for i, v in sorted(masses.items())
    ]
    warm = b"\n".join(
        [b"WARM1 " + dimensions + b" " + str(len(entries)).encode(), *entries, b""]
    )
    bank = b"\n".join([*lines, b""])
    summary = {
        "case": name,
        "prior": sha(prior),
        "original": sha(raw),
        "solution": sha(solution),
        "checkpoint": sha(bank),
        "warm": sha(warm),
        "changed": len(changes),
        "first": first,
        "terms": len(entries),
        "charge": str(total),
    }
    folder = study / "diversity" / ("closing" if final else "hints") / name
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    for filename, blob in (
        ("bank.txt", bank),
        ("warm.txt", warm),
        ("summary.json", encode(summary)),
    ):
        dest = folder / filename
        if not check and not dest.exists():
            dest.write_bytes(blob)
        require(dest.read_bytes() == blob, str(dest))
    print(name, len(changes), len(entries), total, flush=True)
    return summary


def audit(study, name, summary, binary, results):
    """Issue a fresh native verification and independently reconstruct the charge."""
    root = study / "diversity" / results
    folder = root / name
    (root / "logs").mkdir(exist_ok=True)
    for filename, field in (("base.txt", "checkpoint"), ("prior.txt", "prior")):
        require(
            sha((folder / filename).read_bytes()) == summary[field], "transfer input"
        )
    raw = (folder / "stdout").read_text().split()
    info = dict(v.split("=", 1) for v in raw if "=" in v)
    require(
        info["published"] == "1"
        and info["warm_used"] == "1"
        and info["status"] == "verified",
        "unpublished transfer",
    )
    total = Fraction(summary["charge"])
    require(
        Fraction(int(info["warm_n"]), int(info["warm_d"])) == total, "transfer charge"
    )
    result = history.verify(
        root,
        binary,
        root,
        historical_inputs(study.parent)[name],
        name,
        sha((folder / "source.pb").read_bytes()),
        sha((folder / "proof.txt").read_bytes()),
    )
    checked = response_proof.audit(folder / "source.pb", folder / "proof.txt")
    require(
        result["lower"] == int(info["lower"]) == checked["lower"]
        and result["lower"] >= total,
        "proof mismatch",
    )
    (folder / "checked.json").write_bytes(encode({"receipt": result, "audit": checked}))
    print(name, result["lower"], checked["total"], result["proof_sha256"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cases", nargs="+", choices=list(CASES), default=list(CASES))
    cli.add_argument("--check", action="store_true")
    cli.add_argument(
        "--final-d7", action="store_true", help="use the expanded 4,247 bank for d7"
    )
    cli.add_argument(
        "--audit",
        type=Path,
        metavar="BINARY",
        help="replay completed transfers with this native verifier",
    )
    cli.add_argument(
        "--results", default="transfer", help="run.sh output directory under diversity"
    )
    args = cli.parse_args()
    for case in args.cases:
        report = convert(args.study.resolve(), case, args.check, args.final_d7)
        if args.audit:
            audit(
                args.study.resolve(), case, report, args.audit.resolve(), args.results
            )
