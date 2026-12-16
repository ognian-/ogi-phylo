"""Reissue or audit d6, d8 and d10 native parity and growth trials."""

import argparse
import subprocess
import tempfile
from collections import Counter
from fractions import Fraction
from hashlib import sha256
from pathlib import Path

import memory_parity_merge as wire
from construct_records_run import parse

PRIOR = {"d6": 839, "d8": 2213, "d10": 604}


def trials(m, out):
    reach = m.parent / "atg-reach.AOhb4FEy"
    original = m.parent / "atg-shift.vh99z6DD/records"
    rounded = reach / "records/replay/rounded.txt"
    closed = reach / "diversity/hints/d8/bank.txt"
    header, *body = closed.read_bytes().splitlines()
    wire.require(
        header == b"BANK1 15585 17973 1823 5306 1" and body[-1].startswith(b"K 2 138 "),
        "d8 premise",
    )
    # Delete the rounded image and the complete dependency before native discovery.
    base = out / "d8-no-cut.bank"
    raw = b"\n".join([header[:-1] + b"0", *body[:5306], *body[5307:-1], b""])
    if not base.exists():
        base.write_bytes(raw)
    wire.require(base.read_bytes() == raw, "d8 prefix")
    for tag, flags in (
        ("control", ""),
        ("prior", f"--rounded {rounded}"),
        ("parity", "--parity 1 1"),
        ("modular", "--modular 1 200"),
        ("carry", "--parity 1 1 --carry"),
    ):
        yield "d8-" + tag, base, flags
    for case in ("d6", "d10"):
        start = original / case / "expanded/bank.txt"
        for tag, flags in (
            ("control", ""),
            ("parity", "--parity 6 16"),
            ("modular", "--modular 6 16"),
            (
                "combined",
                "--modular 6 16 --parity 6 16 --separate-projections 6 64 --growth 6 16 180 0",
            ),
        ):
            yield case + "-" + tag, start, flags + " --carry"
    start = original / "d6/expanded/bank.txt"
    for tag, count, width, n, seed in (
        ("longer", 12, 16, 180, 0),
        ("narrow", 12, 6, 300, 120),
        ("sibling", 10, 12, 300, 449),
    ):
        name = "d6-" + tag
        yield (
            name,
            start,
            f"--modular {count} 16 --parity {count} 16 --separate-projections {count} 64 --growth {count} {width} {n} {seed} --carry",
        )
        start = out / name / "bank.txt"
    yield (
        "d6-push",
        start,
        "--modular 8 24 --parity 6 8 --separate-projections 6 64 --growth 20 9 300 139 --carry --pivots 65536",
    )
    for case, tag, flags in (
        ("d8", "growth", "--parity 6 16"),
        ("d8", "wide", "--modular 3 200 --parity 3 16"),
        ("d10", "growth", "--modular 3 16 --parity 6 16"),
    ):
        yield (
            case + "-" + tag,
            m / "growth/main" / case / "bank.txt",
            flags + " --carry --pivots 65536",
        )


def continuation(m, out):
    # Later independent calls consume frozen banks. This allows auditing
    # discovery separately from the numerical selection that proposed them.
    root = m / "parity"
    suffix = " --carry --devex --pivots 65536"
    yield (
        "d6-unfold",
        root / "d6-push/bank.txt",
        "--modular 5 64 --parity 4 24 --separate-projections 6 128 --growth 12 26 300 425"
        + suffix,
    )
    joint = wire.merge(
        [
            root / "d6-push/bank.txt",
            *(m / "growth" / d / "d6/bank.txt" for d in ("main", "multi", "extend")),
        ]
    )
    wire.require(joint == (root / "joint.bank").read_bytes(), "changed joint input")
    yield (
        "d6-joint",
        root / "joint.bank",
        "--modular 3 48 --parity 3 16 --growth 10 16 300 237" + suffix,
    )
    yield (
        "d6-mini",
        root / "pool.mini",
        "--modular 8 32 --parity 8 16 --separate-projections 8 128 --growth 10 14 300 538"
        + suffix,
    )
    yield "d6-close", root / "pool.selected", suffix
    header, p, c = wire.parse(root / "pool.selected")
    base = wire.parse(m.parent / "atg-shift.vh99z6DD/records/d6/expanded/bank.txt")[2]
    h0, p0, c0 = wire.parse(root / "few.bank")
    wire.require(
        h0 == header and p0 == p and c0 == base == c[: len(base)], "changed ablation"
    )
    yield "d6-base-cuts", root / "few.bank", suffix
    for limit in (1, 24):
        yield (
            f"d6-cuts-parity{limit}",
            root / "few.bank",
            f"--parity 1 {limit}" + suffix,
        )
    yield (
        "d10-advance",
        root / "ten.selected",
        "--modular 10 64 --parity 6 24 --separate-projections 4 120 --growth 10 16 180 345"
        + suffix,
    )


def audit_rows(base, new, values):
    head, p, c = wire.parse(base)
    dims, primitives, cuts = wire.parse(new)
    wire.require(
        head == dims and p == primitives[: len(p)] and cuts[: len(c)] == c,
        "bank prefix",
    )
    wire.require(
        len(cuts) - len(c) == values["cuts"] + values.get("round_read", 0), "cut count"
    )
    for row, recipe in cuts[len(c) :]:
        op, d, n, *rest = recipe.split()
        ids = list(map(int, rest[::2]))
        d = int(d)
        wire.require(
            op == b"K"
            and d in (2, 3, 5, 7)
            and len(rest) == 2 * int(n)
            and ids == sorted(set(ids)),
            "cut header",
        )
        counts = Counter()
        debit = 0
        for i, k in zip(ids, map(int, rest[1::2]), strict=True):
            wire.require(
                0 <= i < len(primitives) and 0 < k < d, "nested or invalid term"
            )
            rhs, _, width, *terms = map(int, primitives[i][0].split()[1:])
            wire.require(len(terms) == width * 2, "width")
            debit += rhs * k
            for j, v in zip(terms[::2], terms[1::2], strict=True):
                counts[j] += v * k
        q = {j: -(-v // d) for j, v in counts.items() if -(-v // d)}
        rhs, scale, width, *terms = map(int, row.split()[1:])
        wire.require(
            -(-debit // d) == rhs
            and scale == 1
            and width == len(q)
            and len(terms) == 2 * width
            and q == dict(zip(terms[::2], terms[1::2], strict=True)),
            "rounded image",
        )


def run(args, name, base, flags):
    m = args.study
    case = name.split("-")[0]
    prior = m.parent / "atg-shift.vh99z6DD/records" / case / "inputs"
    folder = args.out / name
    if not args.check:
        folder.mkdir()
        (folder / "source.pb").write_bytes((prior / "source.pb").read_bytes())
        cmd = [
            args.binary,
            "joint",
            "--widen-counter",
            "source.pb",
            prior / "prior.txt",
            "proof.txt",
            "16",
            "24000",
            "0",
            "120000000000",
            "4294967296",
            "480000",
            "--bank-out",
            "bank.txt",
            "--bank-in",
            base,
            *flags.split(),
            "--converge",
            "--points",
            prior / "points.txt",
        ]
        result = subprocess.run(
            cmd, cwd=folder, timeout=560, capture_output=True, check=True
        )
        for key in ("stdout", "stderr"):
            (folder / key).write_bytes(getattr(result, key))
    wire.require(
        (folder / "source.pb").read_bytes() == (prior / "source.pb").read_bytes()
        and not (folder / "stderr").read_bytes(),
        "intake",
    )
    v = parse(folder, {"lower": PRIOR[case]}, "start")
    wire.require(
        v["status"] == "verified" and v["converged"] == v["solves"], "incomplete solve"
    )
    bank = folder / "bank.txt"
    audit_rows(base, bank, v)
    if name == "d8-prior":
        wire.require(
            bank.read_bytes()
            == (
                m.parent / "atg-reach.AOhb4FEy/diversity/hints/d8/bank.txt"
            ).read_bytes(),
            "historical parity differs",
        )
    if v["published"] and args.replay:
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            for x in ("proof.txt", "source.pb"):
                (path / x).write_bytes((folder / x).read_bytes())
            (path / "verify.l3").write_text(
                'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,480000);\n'
            )
            res = subprocess.run(
                [args.binary, "--script-mode", "submission", "--script", "verify.l3"],
                cwd=path,
                capture_output=True,
                check=True,
                timeout=500,
                text=True,
            )
            keys = res.stdout.split()
            wire.require(
                "status=verified" in keys and f"lower_bound={v['lower']}" in keys,
                "replay",
            )
    print(
        name,
        v["lower"],
        Fraction(v["pack_n"] + v["pack_extra"], v["pack_d"]),
        v["solves"],
        v.get("mod_added", 0),
        v.get("parity_added", 0),
        v.get("parity_terms", 0),
        v["work"],
        sha256(bank.read_bytes()).hexdigest(),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--replay", action="store_true")
    cli.add_argument("--later", action="store_true")
    args = cli.parse_args()
    args.study, args.binary, args.out = map(
        Path.resolve, (args.study, args.binary, args.out)
    )
    args.out.mkdir(parents=True, exist_ok=True)
    plan = continuation if args.later else trials
    for trial in plan(args.study, args.out):
        run(args, *trial)
