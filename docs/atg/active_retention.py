"""Reissue or audit d7 active checkpoints on the full and pre-closure banks.

Run this on the memory archive and a separate output directory. The reduced
mask cases use a native full fit with its decisive row deliberately withheld.
The prefix cases start from a separate fit made without that row.
"""

import argparse
import hashlib
import json
import subprocess
import time
from pathlib import Path

from memory_archive import check

INPUTS = {
    "source.pb": (
        "source.pb",
        "f55809af6148a7acd5fe52b5061b3629e52101905de433f39c8d3dabdd70afe3",
    ),
    "prior.txt": (
        "prior.txt",
        "462e07d9dc9ef31736d75e0be376cf176d620f1eef5fe846a75273789978a284",
    ),
    "survivor.txt": (
        "survivor.txt",
        "4f5c4d5fabc432974eda60eb1a2c97f97a265a10b812ed35f55b1294d46c5197",
    ),
    "sites.txt": (
        "sites.txt",
        "5c3bb730493146243b33d9bb36caa9f73b8a4b0cf61e607d3910b4849248259f",
    ),
    "bank.txt": (
        "cold/bank.txt",
        "e0eb63cdacef6b4f5350c8566b767d0461f041ae07a64d4c7f1524b1a825b2ca",
    ),
    "start.bank": (
        "start.bank",
        "652d34a7e9836c3682524b496dc106adce6e9e888615f81b735f0876b5fd66bf",
    ),
}
WINNER = 20691
TAGS = {
    "full": (None, True, 0),
    "exact": ("masked.idx", True, 0),
    "passive": ("masked.idx", False, 0),
    "lp": ("masked.idx", False, 1),
    "prefix": (None, True, 0),
    "prefix-exact": ("prefix.idx", True, 0),
    "prefix-price": ("prefix.idx", True, 256),
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def put(path, data, issue):
    if issue:
        with path.open("xb") as f:
            f.write(data)
    check(path.read_bytes() == data, f"changed {path}")


def setup(root, out, issue):
    for name, (origin, pin) in INPUTS.items():
        src = root / "archive" / origin
        check(sha(src) == pin, origin)
        put(out / name, src.read_bytes(), issue)
    p = (out / "start.bank").read_bytes().splitlines()
    q = (out / "bank.txt").read_bytes().splitlines()
    check(q.pop(1 + 21204 + WINNER).startswith(b"P 5 11 6 "), "missing projection")
    check(
        q.pop(1 + WINNER) == b"R 11 1 6 3759 1 5833 1 6391 1 7045 1 10954 1 11659 1",
        "wrong row",
    )
    check(q[1:] == p[1:], "unmatched prefix")
    point = list(map(int, (out / "survivor.txt").read_text().split()[3:]))
    check(
        (out / "sites.txt").read_text().split()[3:] == list(map(str, point[:15585])),
        "unmatched points",
    )
    lost = []
    for i, raw in enumerate((out / "bank.txt").read_bytes().splitlines()[1:21205]):
        _, h, _, _, *terms = raw.split()
        if sum(
            point[int(j)] * int(v) for j, v in zip(terms[::2], terms[1::2], strict=True)
        ) < int(h):
            lost.append(i)
    check(lost == [WINNER] and 3076 + sum(point[:15585]) == 4246, "survivor mismatch")


def read_index(bank, index):
    header, *body = index.read_text().splitlines()
    tag, pin, n, k = header.split()
    count = int(n)
    check(tag == "ACTIVE1" and pin == sha(bank) and len(body) == int(k), "active pin")
    keys = [int(x.split()[1]) for x in body]
    check(
        keys == sorted(set(keys)) and all(0 <= i < count for i in keys),
        "active ordinals",
    )
    check(body == [f"A {i}" for i in keys], "index syntax")
    lines = bank.read_bytes().splitlines()
    *_, primitives, cuts = lines[0].split()
    check(count == int(primitives) + int(cuts), "active row domain")
    live = set(keys)
    for i in live:
        if i >= int(primitives):
            tag, _, width, *terms = lines[1 + count + i].split()
            check(
                tag == b"K"
                and 2 * int(width) == len(terms)
                and set(map(int, terms[::2])) <= live,
                "missing cut dependency",
            )
    return keys


def mask(out, tag, issue):
    keys = read_index(out / tag / "bank.txt", out / tag / "keep.txt")
    if tag == "full":
        check(WINNER in keys, "missing paid projection")
        keys.remove(WINNER)
        name = "masked.idx"
    else:
        keys = [i + (i >= WINNER) for i in keys]
        name = "prefix.idx"
    # The candidate is dormant and no old cut depends on the new ordinal.
    text = [
        f"ACTIVE1 {sha(out / 'bank.txt')} 21204 {len(keys)}",
        *(f"A {i}" for i in keys),
    ]
    put(out / name, ("\n".join(text) + "\n").encode(), issue)
    check(read_index(out / "bank.txt", out / name) == keys, "mask conversion")


def command(tag):
    index, exact, limit = TAGS[tag]
    bank = "start.bank" if tag == "prefix" else "bank.txt"
    point = "survivor.txt" if exact else "sites.txt"
    args = [
        "joint",
        "--widen-counter",
        "../source.pb",
        "../prior.txt",
        "proof.txt",
        16,
        24000,
        0,
        160000000000,
        4294967296,
        720000,
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "../" + bank,
        "--compact-out",
        "keep.txt",
    ]
    if index:
        args += ["--compact-in", "../" + index]
    if limit:
        args += ["--reactivate", limit]
    return list(
        map(
            str,
            [
                *args,
                "--carry",
                "--devex",
                "--pivots",
                65536,
                "--converge",
                "--points",
                "../" + point,
            ],
        )
    )


def solve(binary, out, tag):
    dst = out / tag
    dst.mkdir()
    cmd = command(tag)
    start = time.monotonic()
    run = subprocess.run(
        [binary, *cmd], cwd=dst, capture_output=True, check=False, timeout=760
    )
    (dst / "elapsed").write_text(f"{time.monotonic() - start:.3f}\n")
    (dst / "stdout").write_bytes(run.stdout)
    (dst / "stderr").write_bytes(run.stderr)
    run.check_returncode()
    print(tag, run.stdout.decode().strip(), flush=True)


def fields(raw, name):
    (line,) = [
        line for line in raw.decode().splitlines() if line.startswith(name + " ")
    ]
    pairs = [s.split("=", 1) for s in line[len(name) + 1 :].split()]
    out = {k: int(v) if v.isdigit() else v for k, v in pairs}
    check(len(pairs) == len(out), "duplicate metric")
    return out


def replay(binary, path, d):
    from fractions import Fraction
    from tempfile import TemporaryDirectory

    from response_proof import audit

    proof = path / "proof.txt"
    source = path.parent / "source.pb"
    # The verifier receives a plain receipt and the graph alone.
    with TemporaryDirectory() as work:
        root = Path(work)
        for src in (proof, source):
            (root / src.name).write_bytes(src.read_bytes())
        (root / "verify.l3").write_text(
            'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'
        )
        p = subprocess.run(
            [binary, "--script-mode", "submission", "--script", "verify.l3"],
            cwd=root,
            check=True,
            capture_output=True,
            timeout=360,
        )
    result = fields(p.stdout, "topology_verify S")
    check(
        not p.stderr
        and result["status"] == "verified"
        and result["proof_version"] == 5
        and result["lower_bound"] == d["lower"],
        "fresh verification",
    )
    arithmetic = audit(source, proof)
    check(
        arithmetic["lower"] == d["lower"]
        and Fraction(arithmetic["total"]) == Fraction(d["pack_n"], d["pack_d"]),
        "rational replay",
    )
    return result["work"]


def grade(binary, out, tag):
    path = out / tag
    d = fields((path / "stdout").read_bytes(), "widen")
    check(
        d["status"] == "verified"
        and d["stop"] == "none"
        and not (path / "stderr").read_bytes(),
        "failed trial",
    )
    check(
        d["work"]
        == sum(d[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
        <= 160000000000,
        "meter",
    )
    check(
        d["carry_fallbacks"] + d["carry_restores"] <= d["solves"] - 1, "basis transfers"
    )
    check(
        d["compact_work"] <= d["discovery_work"]
        and d["compact_published"] == d["bank_published"] == 1,
        "sidecar",
    )
    check(
        d["prior"] == 4208 and d["published"] and d["pivot_limit"] == 65536,
        "trial limits",
    )
    bank = out / ("start.bank" if tag == "prefix" else "bank.txt")
    check((path / "bank.txt").read_bytes() == bank.read_bytes(), "bank changed")
    size = (path / "keep.txt").stat().st_size
    check(
        d["write_work"]
        == size + bank.stat().st_size + (path / "proof.txt").stat().st_size
        and d["compact_bytes"] == size,
        "write meter",
    )
    keys = read_index(bank, path / "keep.txt")
    check(len(keys) == d["compact_kept"], "retained count")
    source, exact, cap = TAGS[tag]
    loaded = len(read_index(bank, out / source)) if source else 0
    restored = int(source is not None and exact)
    check(
        d["compact_loaded"] == loaded
        and d["compact_exact"] == d["compact_hits"] == restored,
        "survivor recovery",
    )
    check(d["compact_restored"] <= cap and d["reactivate"] == cap, "LP budget")
    if not cap:
        check(
            d["active_rows"] == (loaded + restored if source else d["bank_rows"]),
            "working set",
        )
    if tag in ("full", "exact"):
        check(d["lower"] == 4247 and WINNER in keys, "missing paid projection")
    if tag in ("passive", "prefix"):
        check(d["lower"] <= 4246, "surviving integer challenger")
    if tag == "full":
        check(
            sha(path / "proof.txt")
            == "f05ae7b9e3ee2bbb37bab0319fec02bcd436c1ff7c5358b259b55ea0c4b64be7",
            "historical Devex proof",
        )
    replay_work = replay(binary, path, d)
    print(
        tag,
        d["active_rows"],
        len(keys),
        d["compact_exact"],
        d["compact_restored"],
        d["carry_restores"],
        d["carry_fallbacks"],
        d["pivots"],
        d["work"],
        d["lower"],
        flush=True,
    )
    return {
        "tag": tag,
        "command": command(tag),
        "bank": sha(bank),
        "index": sha(path / "keep.txt"),
        "proof": sha(path / "proof.txt"),
        "stats": d,
        "independent_work": replay_work,
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("memory", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument(
        "--issue", action="store_true", help="run all solvers in a new directory"
    )
    cli.add_argument(
        "--record",
        action="store_true",
        help="write verification ledger for existing runs",
    )
    args = cli.parse_args()
    args.out.mkdir(exist_ok=not args.issue)
    binary = args.binary.resolve()
    setup(args.memory.resolve(), args.out, args.issue)
    rows = []
    for tag in TAGS:
        if args.issue:
            solve(binary, args.out, tag)
        if tag in ("full", "prefix"):
            mask(args.out, tag, args.issue)
        rows.append(grade(binary, args.out, tag))
    ledger = {"binary": sha(binary), "source": INPUTS["source.pb"][1], "trials": rows}
    put(
        args.out / "verified.json",
        (json.dumps(ledger, sort_keys=True, indent=2) + "\n").encode(),
        args.issue or args.record,
    )
