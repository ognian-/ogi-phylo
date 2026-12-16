"""Reissue d7 native growth stages from a pre-discovery checkpoint."""

import argparse
import json
import shutil
import subprocess
from collections import Counter
from pathlib import Path
from time import monotonic

import reach_records as rr
from active_growth_words import audit as audit_connectors
from construct_records import encode, require, sha, tab
from memory_growth import census, stats

PINS = {
    "source.pb": "f55809af6148a7acd5fe52b5061b3629e52101905de433f39c8d3dabdd70afe3",
    "prior.txt": "462e07d9dc9ef31736d75e0be376cf176d620f1eef5fe846a75273789978a284",
    "bank.txt": "67aebcc7d7d037319990491e563d514eeaae969a5868513fd8f87d245693f43e",
}


def origin(dest):
    original = dest.resolve().parents[1] / "atg-reach.AOhb4FEy/bridge/d7fromstar"
    for name, pin in PINS.items():
        rr.read(original / name, pin)
    return original


ZERO = "POINTS1 1 15585\n" + "0 " * 15584 + "0\n"


def run(args):
    trial = args.dest / args.trial
    original = origin(args.dest)
    trial.mkdir(parents=True)
    for name in ("source.pb", "prior.txt"):
        shutil.copyfile(original / name, trial / name)
    source = args.dest / args.base if args.base else original
    shutil.copyfile(source / "bank.txt", trial / "base.txt")
    (trial / "points.txt").write_text(ZERO)
    opts = []
    for option in (
        "modular",
        "parity",
        "separate_projections",
        "growth",
        "exchange_growth",
    ):
        values = getattr(args, option)
        if values:
            opts.extend(["--" + option.replace("_", "-"), *map(str, values)])
    if args.connectors:
        opts.append("--connectors")
    if args.probe_connectors:
        opts.extend(["--probe-connectors", str(args.probe_connectors)])
    if args.compact:
        opts.extend(["--compact-out", "compact.txt"])
        if args.base and (source / "compact.txt").exists():
            shutil.copyfile(source / "compact.txt", trial / "active.txt")
            opts.extend(["--compact-in", "active.txt"])
        if args.reactivate:
            opts.extend(["--reactivate", str(args.reactivate)])
    opts.append("--carry")
    if not args.ordinary:
        opts.append("--devex")
    opts.extend(["--pivots", str(args.pivots)])
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        str(args.work),
        "4294967296",
        "440000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "base.txt",
        *opts,
        "--converge",
        "--points",
        "points.txt",
    ]
    data = {
        "binary": sha(args.exe.read_bytes()),
        "command": cmd,
        "input": {p.name: sha(p.read_bytes()) for p in trial.iterdir()},
        "base": args.base,
    }
    (trial / "command.json").write_bytes(encode(data))
    print("start", args.trial, *opts, flush=True)
    start = monotonic()
    process = subprocess.run(
        [args.exe.resolve(), *cmd],
        cwd=trial,
        capture_output=True,
        timeout=500,
        check=False,
    )
    data.update(elapsed=monotonic() - start, returncode=process.returncode)
    (trial / "stdout").write_bytes(process.stdout)
    (trial / "stderr").write_bytes(process.stderr)
    (trial / "outcome.json").write_bytes(encode(data))
    require(process.returncode == 0, process.stderr)
    print(
        "done",
        args.trial,
        round(data["elapsed"], 2),
        process.stdout.decode().strip(),
        flush=True,
    )


def lineage(dest, tag):
    """Bind each restart to the exact previous native emission or the old bank."""
    seen = set()
    while tag:
        require(
            tag not in seen and Path(tag).name == tag and tag not in (".", ".."), tag
        )
        seen.add(tag)
        folder = dest / tag
        meta = json.loads((folder / "outcome.json").read_bytes())
        before = json.loads((folder / "command.json").read_bytes())
        require(all(meta[k] == v for k, v in before.items()), "changed command")
        for name, value in meta["input"].items():
            rr.read(folder / name, value)
        require((folder / "points.txt").read_text() == ZERO, "point hint")
        for name in ("source.pb", "prior.txt"):
            rr.read(folder / name, PINS[name])
        cmd = meta["command"]
        require(
            cmd[:5]
            == ["joint", "--widen-counter", "source.pb", "prior.txt", "proof.txt"]
            and cmd[11:15] == ["--bank-out", "bank.txt", "--bank-in", "base.txt"]
            and cmd[-3:] == ["--converge", "--points", "points.txt"],
            "wrong mode",
        )
        allowed = {
            "--growth",
            "--modular",
            "--parity",
            "--separate-projections",
            "--exchange-growth",
            "--connectors",
            "--probe-connectors",
            "--compact-out",
            "--compact-in",
            "--reactivate",
            "--carry",
            "--devex",
            "--pivots",
        }
        require(
            all(k in allowed for k in cmd[15:-3] if k.startswith("--")), "external hint"
        )
        stage = meta["base"]
        src = dest / stage if stage else origin(dest)
        require(
            (folder / "base.txt").read_bytes() == (src / "bank.txt").read_bytes(),
            "base",
        )
        if "--compact-in" in cmd:
            require(
                stage
                and cmd[cmd.index("--compact-in") + 1] == "active.txt"
                and (folder / "active.txt").read_bytes()
                == (src / "compact.txt").read_bytes(),
                "compact",
            )
        s = stats(folder)
        require(
            meta["returncode"] == 0
            and s["work"]
            == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
            <= int(cmd[8])
            and s["peak_bytes"] <= int(cmd[9]),
            "work",
        )
        yield tag, s
        tag = stage


def compact_index(folder):
    """Recheck the checkpoint binding and every active cut's primitive inputs."""
    data = (folder / "bank.txt").read_bytes()
    payload = data.splitlines()
    p, c = map(int, payload[0].split()[-2:])
    n = p + c
    require(len(payload) == 2 * n + 1, "bank records")
    head, *lines = (folder / "compact.txt").read_text().splitlines()
    require(
        head.split() == ["ACTIVE1", sha(data), str(n), str(len(lines))], "active pin"
    )
    indices = []
    for line in lines:
        kind, k = line.split()
        require(kind == "A" and 0 <= int(k) < n, "active ordinal")
        indices.append(int(k))
    active = set(indices)
    require(indices == sorted(active), "active order")
    types = Counter()
    required = set()
    for k in indices:
        recipe = payload[n + 1 + k].split()
        if k < p:
            require(recipe[0] == b"P", "primitive")
            types["P" + recipe[1].decode()] += 1
        else:
            require(recipe[0] == b"K" and int(recipe[2]) * 2 == len(recipe) - 3, "cut")
            ingredients = set(map(int, recipe[3::2]))
            require(ingredients <= active and max(ingredients) < p, "orphaned cut")
            required.update(ingredients)
            types["K"] += 1
    return {
        "rows": n,
        "active": len(active),
        "ingredients": len(required),
        "families": dict(types),
    }


def audit(args):
    stages = list(lineage(args.dest, args.trial))
    for tag, s in stages:
        require(s["status"] == "verified" and s["bank_published"] == 1, tag)
    tag, s = stages[0]
    folder = args.dest / tag
    source = folder / "source.pb"
    proof = folder / "proof.txt"
    spec = next(
        r
        for r in tab(Path(__file__).with_name("reach_intervals.tsv").read_bytes())
        if r["case"] == "d7"
    )
    require(s["lower"] <= int(spec["upper"]) and s["published"] and proof.exists(), tag)
    (args.dest / "logs").mkdir(exist_ok=True)
    v = rr.history.verify(
        args.dest,
        args.exe.resolve(),
        args.dest,
        spec,
        tag,
        sha(source.read_bytes()),
        sha(proof.read_bytes()),
    )
    independent = rr.response_proof.audit(source, proof)
    require(v["lower"] == independent["lower"] == s["lower"] > s["prior"], "receipt")
    report = {
        "binary": sha(args.exe.read_bytes()),
        "bank": sha((folder / "bank.txt").read_bytes()),
        "stages": [t for t, _ in reversed(stages)],
        "total_work": sum(st["work"] for _, st in stages),
        "receipt": v,
        "audit": independent,
        "widths": census(folder / "bank.txt", source, True),
    }
    if (folder / "compact.txt").exists():
        report["compact"] = compact_index(folder)
    if b"\nP 6 " in (folder / "bank.txt").read_bytes():
        report["connector_deltas"] = audit_connectors(folder / "bank.txt", source)
    (folder / "checked.json").write_bytes(encode(report))
    print(tag, "checked", v["lower"], report["total_work"], report["widths"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest", type=Path)
    parser.add_argument("exe", type=Path)
    parser.add_argument("trial")
    parser.add_argument("--base")
    parser.add_argument("--growth", nargs=4, type=int)
    parser.add_argument("--modular", nargs=2, type=int)
    parser.add_argument("--parity", nargs=2, type=int)
    parser.add_argument("--separate-projections", nargs=2, type=int)
    parser.add_argument("--exchange-growth", nargs=2, type=int)
    parser.add_argument("--connectors", action="store_true")
    parser.add_argument("--probe-connectors", type=int)
    parser.add_argument("--compact", action="store_true")
    parser.add_argument("--reactivate", type=int)
    parser.add_argument("--ordinary", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--pivots", default=65536, type=int)
    parser.add_argument("--work", default=240_000_000_000, type=int)
    args = parser.parse_args()
    (audit if args.check else run)(args)


if __name__ == "__main__":
    main()
