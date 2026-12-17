"""Reissue certified endpoints from selected full-bank LP rows."""

import argparse
import json
import shutil
import subprocess
import time
from collections import defaultdict
from fractions import Fraction
from pathlib import Path

import numpy as np
from construct_records_pack import active as sparse
from construct_records_pack import clip
from foundry_face import ARCHIVE, Game, digest, require, sources
from memory_carry import stats
from response_proof import audit


def hint(game, prices, ids, path):
    with path.open() as stream:
        header = stream.readline().split()[1:]
        denominators = [int(stream.readline().split()[2]) for _ in game.b]
    rows, masses = sparse(game.bank, prices)
    cuts = clip(rows, masses)
    require(set(cuts) <= set(ids), "use of unavailable rows")
    lines = [f"WARM1 {' '.join(header)} {len(cuts)}"]
    total = Fraction(game.bank.base)
    loads = defaultdict(Fraction)
    for i, w in sorted(cuts.items()):
        paid = w * denominators[i]
        lines.append(f"M {i} {paid.numerator} {paid.denominator}")
        total += w * int(game.b[i])
        row = game.bank.rows.getrow(i)
        for j, v in zip(row.indices, row.data, strict=True):
            loads[int(j)] += w * int(v)
    require(
        all(v <= int(j < game.bank.sites) for j, v in loads.items()), "exact overload"
    )
    return "\n".join(lines) + "\n", total, sorted(cuts)


def prepare(case, origin, folder):
    require(
        case in ("d1", "d7", "d10"),
        "use foundry_face_attach on the cold d3/d4 premises",
    )
    for name in ("source.pb", "prior.txt"):
        shutil.copyfile(origin / name, folder / name)
    # A site-only hint triggers no dormant integer restoration.
    with (folder.parent.parent / "bank.txt").open() as stream:
        sites = int(stream.readline().split()[1])
    (folder / "points.txt").write_text(f"POINTS1 1 {sites} " + "0 " * sites + "\n")


def run(args, case, key):
    path = args.root / case
    game = Game(path / "bank.txt")
    if key == "first":
        frame = np.load(path / "frame-000.npz")
        ids = np.union1d(frame["active"], frame["bundle"])
        prices = frame["payment"]
    else:
        ids = np.load(path / (key + ".npy"))
        _, _, prices = game.solve(ids)
    raw, total, admitted = hint(game, prices, ids, path / "bank.txt")
    folder = path / "native" / key
    binary = args.binary.resolve()
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "160000000000",
        "4294967296",
        "440000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "../../bank.txt",
        "--warm",
        "hint.txt",
        "--pivots",
        "1",
        "--points",
        "points.txt",
    ]
    if not args.check:
        folder.mkdir(parents=True)
        prepare(case, sources(args.archive, case).resolve(), folder)
        (folder / "hint.txt").write_text(raw)
        t = time.monotonic()
        result = subprocess.run(
            [binary, *cmd], cwd=folder, timeout=500, capture_output=True, check=False
        )
        (folder / "elapsed").write_text(str(time.monotonic() - t))
        (folder / "stdout").write_bytes(result.stdout)
        (folder / "stderr").write_bytes(result.stderr)
        result.check_returncode()
    require((folder / "hint.txt").read_text() == raw, "deterministic payments")
    s = stats((folder / "stdout").read_text())
    require(
        s["status"] == "verified"
        and s["stop"] == "none"
        and s["warm_used"]
        and s["published"]
        and s["bank_published"]
        and s["pivots"] <= 1,
        "native result",
    )
    require(digest(path / "bank.txt") == digest(folder / "bank.txt"), "changed catalog")
    require(
        total
        == Fraction(s["warm_n"], s["warm_d"])
        == Fraction(s["pack_n"], s["pack_d"])
        and len(admitted) == s["warm_count"] == s["selected"],
        "native charge",
    )
    require(
        s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write")),
        "native work",
    )
    proof = {}
    if s["published"]:
        script = 'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'
        if not args.check:
            (folder / "verify.l3").write_text(script)
        require((folder / "verify.l3").read_text() == script, "verification command")
        r = subprocess.run(
            [binary, "--script-mode", "submission", "--script", "verify.l3"],
            cwd=folder,
            capture_output=True,
            check=True,
            timeout=360,
        )
        require(stats(r.stdout.decode())["lower_bound"] == s["lower"], "native replay")
        info = audit(folder / "source.pb", folder / "proof.txt")
        require(
            info["lower"] == s["lower"] and Fraction(info["total"]) == total,
            "independent totals",
        )
        proof = {
            "sha": digest(folder / "proof.txt"),
            "lower": info["lower"],
            "extra": info["extra"],
        }
    record = {
        "command": cmd,
        "binary": digest(binary),
        "archive": digest(path / "bank.txt"),
        "source": digest(folder / "source.pb"),
        "prior": digest(folder / "prior.txt"),
        "raw": str(total),
        "stats": s,
        "admitted": admitted,
        "proof": proof,
    }
    report = folder / "checked.json"
    if not args.check:
        report.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n")
    require(record == json.loads(report.read_text()), "record changed")
    print(case, key, total, s["lower"], s["work"], flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("case")
    p.add_argument("keys", nargs="+")
    p.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--binary", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    args.binary = args.binary or args.archive / ARCHIVE / "release/install/bin/larch3"
    for k in args.keys:
        run(args, args.case, k)
