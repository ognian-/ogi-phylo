"""Issue d7 strengthening controls and replay every published receipt."""

import argparse
import json
import shutil
import subprocess
from fractions import Fraction
from math import ceil, gcd
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic

import active_growth as history
import construct_records_bank as banks
import numpy as np
import reach_records as rr
from construct_records import encode, require, sha, tab
from foundry_growth import PINS, POINT, prior, read
from memory_growth import stats


def issue(a):
    t = a.root / a.tag
    t.mkdir(parents=True)
    old = prior(a.root)
    for name in ("source.pb", "prior.txt"):
        data = read(old / "wider" / name, history.PINS[name])
        (t / name).write_bytes(data)
    if a.base in PINS:
        base = old / a.base
        read(base / "bank.txt", PINS[a.base])
        list(history.lineage(old, a.base))
    else:
        base = a.root / a.base
    shutil.copyfile(base / "bank.txt", t / "base.txt")
    x = read(old / "joint.txt", POINT) if a.point else history.ZERO.encode()
    if a.extra:
        y = np.vstack(
            [
                banks.decode(x, b"POINTS2"),
                *[banks.decode((a.root / p).read_bytes(), b"POINTS2") for p in a.extra],
            ]
        )
        x = banks.wire(y)
    (t / "points.txt").write_bytes(x)
    flags = []
    if a.warm:
        caps = json.loads((base / "caps.json").read_bytes())
        lines = (t / "base.txt").read_bytes().splitlines()
        require(caps["bank"] == sha((t / "base.txt").read_bytes()), "LP hint digest")
        terms = []
        for i, n, d in caps["certificate"]["multipliers"]:
            w = Fraction(n, d) * int(lines[i + 1].split()[2])
            terms.append(f"M {i} {w.numerator} {w.denominator}")
        text = (
            "WARM1 " + lines[0].decode().split(" ", 1)[1] + " " + str(len(terms)) + "\n"
        )
        (t / "warm.txt").write_text(text + "\n".join(terms) + "\n")
        flags.extend(["--warm", "warm.txt"])
    if a.connectors:
        flags.append("--connectors")
    if a.networks:
        flags.extend(["--networks", *map(str, a.networks)])
    if a.equiv:
        flags.extend(["--equiv", str(a.equiv)])
    if a.active:
        f = base / (a.active + ".txt")
        shutil.copyfile(f, t / "active.txt")
        flags.extend(["--compact-out", "compact.txt", "--compact-in", "active.txt"])
        if a.restore:
            flags.extend(["--reactivate", str(a.restore)])
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "240000000000",
        "4294967296",
        "440000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "base.txt",
        *flags,
        "--carry",
        "--devex",
        "--pivots",
        str(a.pivots),
        "--converge",
        *(["--residue-threshold"] if a.threshold else []),
        "--points",
        "points.txt",
    ]
    data = {
        "binary": sha(a.exe.read_bytes()),
        "command": cmd,
        "input": {p.name: sha(p.read_bytes()) for p in t.iterdir()},
        "base": a.base,
    }
    (t / "command.json").write_bytes(encode(data))
    print("start", a.tag, cmd, flush=True)
    ts = monotonic()
    p = subprocess.run(
        [a.exe.resolve(), *cmd], cwd=t, capture_output=True, timeout=500, check=False
    )
    (t / "stdout").write_bytes(p.stdout)
    (t / "stderr").write_bytes(p.stderr)
    data.update(elapsed=monotonic() - ts, returncode=p.returncode)
    (t / "outcome.json").write_bytes(encode(data))
    print(
        "end",
        a.tag,
        round(data["elapsed"], 2),
        p.stdout.decode().strip(),
        p.stderr.decode(),
        flush=True,
    )
    require(p.returncode == 0, "native error")


def audit(a):
    spec = next(
        r
        for r in tab(Path(__file__).with_name("reach_intervals.tsv").read_bytes())
        if r["case"] == "d7"
    )
    root = a.root
    (root / "logs").mkdir(exist_ok=True)
    tag = a.tag
    t = root / tag
    meta = json.loads((t / "outcome.json").read_bytes())
    for name, pin in meta["input"].items():
        read(t / name, pin)
    for name in ("source.pb", "prior.txt"):
        read(t / name, history.PINS[name])
    s = stats(t)
    require(
        s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
        <= 240000000000
        and s["peak_bytes"] <= 4294967296,
        "native budget",
    )
    require(
        s["status"] == "verified"
        and s["published"]
        and s["bank_published"]
        and meta["returncode"] == 0,
        "publication",
    )
    proof = t / "proof.txt"
    source = t / "source.pb"
    v = rr.history.verify(
        root,
        a.exe.resolve(),
        root,
        spec,
        tag,
        sha(source.read_bytes()),
        sha(proof.read_bytes()),
    )
    if "--residue-threshold" in meta["command"] and v["lower"] == 4247:
        import foundry_growth_parity

        independent = foundry_growth_parity.audit(source, proof)
    else:
        independent = rr.response_proof.audit(source, proof)
    require(v["lower"] == independent["lower"] == s["lower"] <= 4247, "replay")
    report = {
        "native": v,
        "audit": independent,
        "verifier": sha(a.exe.read_bytes()),
        "bank": sha((t / "bank.txt").read_bytes()),
    }
    if (t / "compact.txt").exists():
        report["compact"] = history.compact_index(t)
    (t / "checked.json").write_bytes(encode(report))
    print(tag, "checked", v["lower"], flush=True)


def mutate(a):
    t = a.root / a.tag
    good = json.loads((t / "checked.json").read_bytes())
    proof = (t / "proof.txt").read_bytes()
    h = rr.history.parse(proof.decode(), "topology_certify")
    q = Fraction(h["hybrid_numerator"]) / int(h["hybrid_denominator"])
    n, d = map(int, (h["hybrid_extra_numerator"], h["hybrid_extra_denominator"]))
    increased = next(j for j in range(n + 1, n + 20) if gcd(j, d) == 1)
    require(
        ceil(q + Fraction(increased, d)) == good["native"]["lower"] == 4247,
        "mutation endpoint",
    )
    before = f"hybrid_extra_numerator={n}".encode()
    after = f"hybrid_extra_numerator={increased}".encode()
    require(proof.count(before) == 1 and len(before) == len(after), "mutation target")
    raw = proof.replace(before, after)
    with TemporaryDirectory() as work:
        path = Path(work)
        shutil.copyfile(t / "source.pb", path / "source.pb")
        (path / "proof.txt").write_bytes(raw)
        (path / "verify.l3").write_text(rr.history.SCRIPT)
        proc = subprocess.run(
            [a.exe.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
            cwd=path,
            capture_output=True,
            timeout=360,
            check=False,
        )
        (t / "mutation.stdout").write_bytes(proc.stdout)
        (t / "mutation.stderr").write_bytes(proc.stderr)
    v = rr.history.parse(proc.stdout.decode(), "topology_verify")
    require(
        v["accepted"] == "0"
        and v["status"] == "invalid"
        and v["stop"] == "invalid"
        and v["code"] == "2",
        "corrupt bonus",
    )
    data = {
        "binary": sha(a.exe.read_bytes()),
        "original": sha(proof),
        "changed": sha(raw),
        "before": n,
        "after": increased,
        "d": d,
        "receipt": v,
    }
    (t / "mutation.json").write_bytes(encode(data))
    print(a.tag, n, increased, v["status"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("exe", type=Path)
    cli.add_argument("tag")
    cli.add_argument("--base", default="wider")
    cli.add_argument("--active", default="compact")
    cli.add_argument("--point", action="store_true")
    cli.add_argument("--extra", action="append")
    cli.add_argument("--threshold", action="store_true")
    cli.add_argument("--warm", action="store_true")
    cli.add_argument("--connectors", action="store_true")
    cli.add_argument("--networks", nargs=3, type=int)
    cli.add_argument("--equiv", type=int)
    cli.add_argument("--pivots", type=int, default=8192)
    cli.add_argument("--restore", type=int)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--mutate", action="store_true")
    a = cli.parse_args()
    (mutate if a.mutate else audit if a.check else issue)(a)
