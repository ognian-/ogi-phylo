"""Issue a compact recipe bank, refit cold in native Larch3, then verify separately."""

import argparse
import resource
import subprocess
import time
from pathlib import Path

import numpy as np
from active_spectral import SEEDS, TEST, M, inputs, pin, rr
from active_spectral_run import ARMS, freeze
from frontier_actions import digest, read, require
from memory_parity_exchange import encode, wire


def sparse(root, case, src):
    path, source = inputs(root, case, True)
    h, rows, cuts = wire.parse(path)
    h0, prefix, known = wire.parse(path.parent / "start.bank")
    require(
        h == h0 and prefix == rows[: len(prefix)] and known == cuts[: len(known)],
        "premise drift",
    )
    mass = np.fromfile(src / "mass.f64", dtype="<f8")
    n, k = len(rows), len(cuts)
    data = read(src / "result.json")
    require(n + k + len(data["added"]) == len(mass), "shape")
    # Keep the original checkpoint, positive primitives and every parent
    # of each retained modular row. Explicitly remap zero-based ordinals.
    alive = set(range(len(prefix)))
    alive.update(map(int, np.flatnonzero(mass[:n] > 1e-10)))
    selected = []
    for i in np.flatnonzero(mass[n : n + k] > 1e-10):
        if i < len(known):
            continue
        row, recipe = cuts[i]
        alive.update(map(int, recipe.split()[3::2]))
        selected.append((row, recipe))
    order = {i: j for j, i in enumerate(sorted(alive))}
    reduced = [rows[i] for i in order]
    for row, recipe in selected:
        known.append((row, wire.remap(recipe, order)))
    codes = rr.columns(*rr.data(source))
    used = 0
    for (js, b), weight in zip(data["added"], mass[n + k :], strict=True):
        key = tuple(js)
        require(rr.debit(codes, key) == b, "incorrect exchange")
        if weight <= 1e-10:
            continue
        reduced.append(
            (
                rr.record(dict.fromkeys(key, 1), b).encode(),
                f"P 5 {b} {len(key)} ".encode()
                + b" ".join(f"{j + 1} 1".encode() for j in key),
            )
        )
        used += 1
    return encode(h, reduced, known), [len(reduced), len(known), used]


def now():
    cpu = resource.getrusage(resource.RUSAGE_CHILDREN)
    return time.process_time() + cpu.ru_utime + cpu.ru_stime


def replay(root, case, seed, arm, check):
    start = now()
    wall = time.monotonic()
    exe = root.parent / M / "release/install/bin/larch3"
    src = root / "spectral/test" / case / str(seed) / arm
    folder = root / "spectral/replay" / case / str(seed) / arm
    if not check:
        folder.mkdir(parents=True)
    old, source = inputs(root, case, True)
    binary, counts = sparse(root, case, src)
    command = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "200000000000",
        "4294967296",
        "360000",
        "--bank-out",
        "refit.bank",
        "--bank-in",
        "input.bank",
        "--devex",
        "--pivots",
        "65536",
        "--converge",
        "--points",
        "points.txt",
    ]
    verify = ["--script-mode", "submission", "--script", "verify.l3"]
    pin(folder / "input.bank", binary, check)
    for name in ("source.pb", "prior.txt", "points.txt", "verify.l3"):
        pin(folder / name, (old.parent / name).read_bytes(), check)
    pin(
        folder / "plan.json",
        rr.encode(
            {
                "binary": digest(exe),
                "source": digest(source),
                "bank": rr.sha(binary),
                "command": command,
                "verify": verify,
                "result": digest(src / "result.json"),
                "mass": digest(src / "mass.f64"),
                "counts": counts,
            }
        ),
        check,
    )
    build = now() - start
    if not check:
        run = subprocess.run(
            [exe, *command], cwd=folder, capture_output=True, timeout=430, check=False
        )
        pin(folder / "stdout", run.stdout)
        pin(folder / "stderr", run.stderr)
        require(run.returncode == 0, run.stderr)
    fit = now() - start - build
    data = dict(t.split("=", 1) for t in (folder / "stdout").read_text().split()[1:])
    require(data["status"] == "verified" and data["published"] == "1", str(data))
    total = int(data["pack_n"]) / int(data["pack_d"])
    lp = read(src / "result.json")["records"][-1]["value"]
    require(total <= lp + 1e-5, "overclaim")
    signed = subprocess.run(
        [exe, *verify], cwd=folder, capture_output=True, timeout=330, check=True
    )
    pin(folder / "verified.txt", signed.stdout, check)
    upper = {"d6": 853, "d10": 629}[case]
    lower = int(data["lower"])
    ok = dict(t.split("=", 1) for t in signed.stdout.decode().split() if "=" in t)
    require(
        ok["accepted"] == "1"
        and int(ok["lower_bound"]) == lower
        and int(ok["upper_bound"]) == upper
        and ok["actual_ua"] == "0"
        and int(ok["globally_optimal"]) == int(lower == upper),
        "failed verifier",
    )
    record = {
        "case": case,
        "seed": seed,
        "arm": arm,
        "charge": total,
        "n": int(data["pack_n"]),
        "d": int(data["pack_d"]),
        "lower": lower,
        "LP": lp,
        "slip": lp - total,
        "used": counts[-1],
        "work": int(data["work"]),
        "peak": int(data["peak_bytes"]),
        "replay": int(ok["work"]),
        "pivots": int(data["pivots"]),
        "proof": digest(folder / "proof.txt"),
        "verified": rr.sha(signed.stdout),
    }
    if not check:
        pin(
            folder / "cpu.json",
            rr.encode(
                {
                    "build": build,
                    "fit": fit,
                    "verify": now() - start - build - fit,
                    "total": now() - start,
                    "wall": time.monotonic() - wall,
                }
            ),
        )
    pin(folder / "receipt.json", rr.encode(record), check)
    print(
        case,
        seed,
        arm,
        round(total, 8),
        lower,
        counts,
        round(now() - start, 3),
        flush=True,
    )


def main(root, check, watch, case=None, seed=None, arm=None):
    require(
        (root / "spectral/freeze.json").read_bytes() == freeze(root), "changed setup"
    )
    q = [
        (name, s, a)
        for s in ([seed] if seed else SEEDS)
        for a in ([arm] if arm else ARMS)
        for name in ([case] if case else TEST)
    ]
    while q:
        for name, s, a in q.copy():
            folder = root / "spectral/replay" / name / str(s) / a
            src = root / "spectral/test" / name / str(s) / a
            if (folder / "receipt.json").exists() and not check:
                q.remove((name, s, a))
                continue
            if watch and not (src / "timing.json").exists():
                continue
            replay(root, name, s, a, check)
            q.remove((name, s, a))
        if q:
            time.sleep(1)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--case", choices=TEST)
    cli.add_argument("--seed", type=int)
    cli.add_argument("--arm", choices=ARMS)
    cli.add_argument("--watch", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check, args.watch, args.case, args.seed, args.arm)
