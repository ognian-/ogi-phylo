"""Reconstruct selected supports and replay independent all-topology certificates."""

import argparse
import resource
import time
from pathlib import Path

import numpy as np
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from memory_spectral import LARGE, REACH, SMALL, paths, rr, settings


def structural(raw):
    head = "topology_certify S "
    lines = raw.splitlines(keepends=True)
    (ix,) = [j for j, s in enumerate(lines) if s.startswith(head)]
    meta = dict(token.split("=", 1) for token in lines[ix][len(head) :].split())
    if meta["proof_version"] == "5":
        prior = meta["hybrid_prior"]
        meta = {k: v for k, v in meta.items() if not k.startswith("hybrid_")}
        gap = int(meta["upper_bound"]) - int(prior)
        meta.update(
            proof_version="3",
            lower_bound=prior,
            gap=str(gap),
            globally_optimal=str(int(gap == 0)),
            status="bounded" if gap else "optimal",
        )
        lines[ix] = head + " ".join(f"{k}={v}" for k, v in meta.items()) + "\n"
        lines = [s for s in lines if not s.startswith("topology_certify_hybrid S ")]
    return "".join(lines), int(meta["weight_rows"]), int(meta["lower_bound"])


def make(bank, weights, wire, wcount, pool):
    # Reinsert supported new rows between old primitives and cuts.
    n = len(bank.rhs)
    lines = wire.splitlines()
    header = lines[0].split()
    k = int(header[-1])
    selected = {
        key: b
        for (key, b), v in zip(pool.items(), weights[n:], strict=True)
        if v > 1e-10
    }
    header[-2] = str(n - k + len(selected))
    records = [rr.record(dict.fromkeys(key, 1), b) for key, b in selected.items()]
    keys = [f"P 0 {j} 0" for j in range(wcount, wcount + len(records))]
    result = "\n".join(
        [
            " ".join(header),
            *lines[1 : n - k + 1],
            *records,
            *lines[n - k + 1 : 2 * n - k + 1],
            *keys,
            *lines[2 * n - k + 1 :],
            "",
        ]
    )
    use = np.r_[weights[: n - k], weights[n:][weights[n:] > 1e-10], weights[n - k : n]]
    return selected, result, use


def proof(folder, bank, path, prior, codes):
    log = read(folder / "trajectory.json")
    weights = np.fromfile(folder / "mass.f64", dtype="<f8")
    pool = {}
    for step in log["records"]:
        for row, b, family in step["outcomes"]:
            key = tuple(row)
            require(rr.debit(codes, key) == b and key not in pool, "wrong row")
            require(
                all(
                    tuple(sorted(step["paths"][i][1][: step["paths"][i][0]])) == key
                    for i in family
                ),
                "trace",
            )
            pool[key] = b
    structure, count, base = structural(prior)
    selected, wire, masses = make(bank, weights, path.read_text(), count, pool)
    temp = folder / "compressed.txt"
    if not temp.exists():
        temp.write_text(wire)
    require(temp.read_text() == wire, "different reduced bank")
    charge = rr.clipped(temp, rr.banks.load(temp), masses)
    require(
        float(rr.Fraction(charge["total"])) <= log["records"][-1]["value"] + 1e-5,
        "overclaim",
    )
    if charge["endpoint"] <= base or (
        log["case"] in LARGE
        and charge["endpoint"]
        <= int(rr.history.parse(prior, "topology_certify")["lower_bound"])
    ):
        # Keep the older structural certificate. A weaker mixed claim
        # cannot improve it and does not need to be attached.
        return prior, charge, len(selected), False
    if selected:
        structure = rr.attach_weights(structure, selected, count)
    return rr.native_hybrid.attach(structure, charge), charge, len(selected), True


def now():
    cpu = resource.getrusage(resource.RUSAGE_CHILDREN)
    return time.process_time() + cpu.ru_utime + cpu.ru_stime


def certificate(store, source, body, binary, spec, check=False):
    key = rr.sha(body)
    p = store / key
    if not p.exists() and not check:
        p.mkdir(parents=True)
        (p / "source.pb").write_bytes(source)
        (p / "proof.txt").write_bytes(body)
    require(
        (p / "proof.txt").read_bytes() == body
        and (p / "source.pb").read_bytes() == source,
        "content address",
    )
    checked = p / "checked.json"
    if not checked.exists() or check:
        t = now()
        wall = time.monotonic()
        result = rr.history.verify(store, binary, store, spec, key, rr.sha(source), key)
        seconds = now() - t
        elapsed = time.monotonic() - wall
        audit = None
        if result["version"] == 5:
            audit = rr.response_proof.audit(p / "source.pb", p / "proof.txt")
            require(result["lower"] == audit["lower"], "receipt disagreement")
        wire = rr.encode({"binary": digest(binary), "receipt": result, "audit": audit})
        if not check:
            checked.write_bytes(wire)
            (p / "cost.json").write_bytes(
                rr.encode({"cpu": now() - t, "verification": seconds, "wall": elapsed})
            )
        else:
            require(checked.read_bytes() == wire, "replay mismatch")
    entry = read(checked)
    require(
        entry["binary"] == digest(binary) and entry["receipt"]["proof_sha256"] == key,
        "stale proof",
    )
    return entry["receipt"], read(p / "cost.json")


def run(m, case, check, seed=None, arm=None):
    spec = extract(Path(__file__).with_name("reach_intervals.tsv"), ("case",))[case,]
    binary = m.parent / REACH / "final/install/bin/larch3"
    root = m / "spectral"
    store = root / "receipts" / case
    (store / "logs").mkdir(parents=True, exist_ok=True)
    path, source, prior = paths(m, case)
    bank = rr.banks.load(path)
    codes = rr.columns(*rr.data(source))
    old = m.parent / spec["lower_owner"]
    require(
        digest(old / "source.pb") == spec["lower_source_file_sha256"]
        and digest(old / "proof.txt") == spec["lower_proof_sha256"],
        "register",
    )
    baseline, _ = certificate(
        store,
        (old / "source.pb").read_bytes(),
        (old / "proof.txt").read_bytes(),
        binary,
        spec,
        check,
    )
    require(baseline["lower"] == int(spec["lower"]), "wrong incumbent")
    done = {baseline["proof_sha256"]}
    cfg = settings(case)
    for s in [seed] if seed else cfg["seeds"]:
        for a in [arm] if arm else cfg["arms"]:
            d = root / case / str(s) / a
            t = now()
            raw, obj, count, attached = proof(d, bank, path, prior.read_text(), codes)
            build = now() - t
            key = rr.sha(raw.encode())
            result, expense = certificate(
                store,
                source.read_bytes(),
                raw.encode(),
                binary,
                spec,
                check and key not in done,
            )
            done.add(key)
            require(
                result["lower"] >= obj["endpoint"]
                and (not attached or obj["endpoint"] == result["lower"]),
                "new bound",
            )
            row = {
                "baseline": baseline["lower"],
                "selected": count,
                "charge": obj["total"],
                "rounded": obj["endpoint"],
                "attached": attached,
                "lower": result["lower"],
                "reported": max(result["lower"], baseline["lower"]),
                "verify_work": result["work"],
                "verify_peak": result["peak_bytes"],
                "receipt": key,
                "prior": baseline["proof_sha256"],
                "mass": digest(d / "mass.f64"),
                "trajectory": digest(d / "trajectory.json"),
            }
            if not check and not (d / "replay.json").exists():
                (d / "replay.json").write_bytes(rr.encode(row))
                (d / "replay_time.json").write_bytes(
                    rr.encode({"build": build, **expense})
                )
            require(read(d / "replay.json") == row, "changed outcome")
            print(
                "accepted",
                case,
                s,
                a,
                obj["total"],
                result["lower"],
                baseline["lower"],
                round(build + expense["cpu"], 3),
                flush=True,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=(*SMALL, *LARGE))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--seed", type=int)
    cli.add_argument("--arm")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.check, args.seed, args.arm)
