"""Paired native C3 and C3 + shapes on the 200 historical G4 fixtures."""

import argparse
import json
import shutil
import subprocess
import tempfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import response_proof
from diverge_quartet import dataset, require, sha, tsv
from repl import bound, receipt
from shell_replay import invoke, verify

LIMITS = 2_000_000_000, 256 << 20, 300_000
TRIAL = 6, 20_000, 3


def prepare(binary, dest, record, frozen):
    src, _, meta, _, shape = record
    prior = shape.with_name("proof-000000")
    dest.mkdir()
    for name in ("source.pb", "proof.txt", "witness.pb"):
        shutil.copyfile(prior / name, dest / name)
    require(sha(dest / "source.pb") == meta["source"])
    h, _ = receipt((dest / "proof.txt").read_text())
    require(h["lower_bound"] == int(src["native"]) and h["witness_pin_available"])
    v, _ = verify(binary, dest, proof="proof.txt", witness=True, limits=LIMITS)
    require(
        v["lower_bound"] == h["lower_bound"] and v["upper_bound"] == h["upper_bound"]
    )
    if h["structural_rows"]:
        return "proof.txt", h, "original"
    # All unqualified originals are already at their enumerated optima.
    # Record weaker structural starts separately as a sensitivity check.
    require(int(src["optimum"]) == h["lower_bound"])
    for work in (50_000, 100_000, 200_000, 30_000, 20_000):
        label = f"short-{work}"
        proof = label + ".stdout"
        if frozen:
            # Preserve time stamps and script provenance on byte-for-byte
            # comparisons. Verify each stored premise again in a fresh process.
            shutil.copyfile(frozen / dest.name / proof, dest / proof)
            raw = (dest / proof).read_text()
        else:
            raw, _ = invoke(
                binary,
                dest,
                label,
                f"topology_certify(S,W,{work},67108864,30000)",
                witness=True,
            )
        short, _ = receipt(raw)
        if short["structural_rows"] and short["proof_version"] in (2, 3):
            checked, _ = invoke(
                binary,
                dest,
                label + "-replay",
                f'topology_verify(S,W,"{proof}",{LIMITS[0]},{LIMITS[1]},{LIMITS[2]})',
                witness=True,
                timeout=330,
            )
            (v,) = [
                bound["fields"](line.split()[2:])
                for line in checked.splitlines()
                if line.startswith("topology_verify S ")
            ]
            if v["status"] == "unresolved":
                continue
            require(
                v["status"] == "verified"
                and v["lower_bound"] == short["lower_bound"] <= h["lower_bound"]
            )
            return proof, short, "short"
    return "proof.txt", h, "unavailable"


def run(binary, dest, mode, premise, h, optimum):
    switch = "--widen" if mode == "control" else "--widen-shapes"
    target = mode + ".txt"
    p = subprocess.run(
        [
            binary,
            "joint",
            switch,
            "source.pb",
            premise,
            target,
            *map(str, TRIAL + LIMITS),
            "witness.pb",
            *(["--panels", "7", "1"] if mode == "full" else []),
        ],
        cwd=dest,
        text=True,
        capture_output=True,
        check=False,
        timeout=330,
    )
    (dest / (mode + ".stdout")).write_text(p.stdout)
    (dest / (mode + ".stderr")).write_text(p.stderr)
    require(p.returncode == 0 and p.stdout.startswith("widen "), (dest, p))
    s = bound["fields"](p.stdout.split()[1:])
    require(s["work"] <= LIMITS[0] and s["peak_bytes"] <= LIMITS[1])
    require(
        s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
    )
    require(s["prior"] == h["lower_bound"])
    require((dest / target).is_file() == bool(s["published"]))
    require(s["status"] in ("verified", "unresolved"))
    if s["status"] == "verified":
        require(s["stop"] == "none" and h["lower_bound"] <= s["lower"] <= optimum)
    else:
        require(s["stop"] != "none" and not s["published"] and "lower" not in s)
    fields = {
        "published": s["published"],
        "stop": s["stop"],
        "work": s["work"],
        "peak": s["peak_bytes"],
        "panels": s.get("shape_panels", 0),
        "added": s.get("shape_added", 0),
    }
    if not s["published"]:
        require(s.get("lower", s["prior"]) == s["prior"])
        return {**fields, "lower": s["prior"], "verify": 0}
    v, _ = verify(
        binary, dest, proof=target, name=mode + "-replay", witness=True, limits=LIMITS
    )
    require(v["lower_bound"] == s["lower"] and v["upper_bound"] == h["upper_bound"])
    audit = response_proof.audit(dest / "source.pb", dest / target)
    require(audit["lower"] == s["lower"])
    return {**fields, "verify": v["work"], **audit}


def worker(params):
    binary, previous, out, record, frozen = params
    src, historical, meta, *_ = record
    index, optimum = int(src["case"]), int(src["optimum"])
    dest = out / f"{index:03}"
    proof, h, group = prepare(binary, dest, record, frozen)
    old = max(int(historical[k]) for k in ("mixed", "g4", "native"))
    row = {
        "case": index,
        "group": group,
        "n": src["n"],
        "sites": h["sites"],
        "optimum": optimum,
        "native": int(src["native"]),
        "g4": int(historical["mixed"]),
        "previous": old,
        "start": h["lower_bound"],
        "budget": h["work_limit"],
        "source": meta["source"],
        "premise": sha(dest / proof),
        "original": sha(dest / "proof.txt"),
        "witness": sha(dest / "witness.pb"),
    }
    if group != "unavailable":
        for mode in ("control", "sampled", "joint", "full"):
            stats = run(
                previous if mode == "sampled" else binary, dest, mode, proof, h, optimum
            )
            row.update({mode + "_" + k: v for k, v in stats.items()})
    return row


def summarize(rows, group, mode):
    subset = [r for r in rows if r["group"] == group]
    a = {"group": group, "mode": mode, "cases": len(subset)}

    def count(fn):
        return sum(bool(fn(r)) for r in subset)

    for k in ("start", "native", "g4", "previous"):
        a["exact_" + k] = count(lambda r, k=k: r[k] == r["optimum"])
    k = mode + "_"
    a.update(
        exact=count(lambda r: r[k + "lower"] == r["optimum"]),
        wins=count(lambda r: r[k + "lower"] > r["control_lower"]),
        losses=count(lambda r: r[k + "lower"] < r["control_lower"]),
        points=sum(r[k + "lower"] - r["control_lower"] for r in subset),
        above_previous=count(lambda r: r[k + "lower"] > r["previous"]),
        pooled_exact=count(
            lambda r: max(r["previous"], r[k + "lower"]) == r["optimum"]
        ),
        published=count(lambda r: r[k + "published"]),
        stopped=count(lambda r: r[k + "stop"] != "none"),
        with_q=count(lambda r: r.get(k + "q")),
        with_q_cuts=count(lambda r: r.get(k + "q_cuts")),
        shared=count(lambda r: r.get(k + "shared_sites")),
        paired=count(lambda r: r.get(k + "paid_q") and r.get(k + "paid_other")),
        q_rows=sum(r.get(k + "q", 0) for r in subset),
        stronger=sum(r.get(k + "q_stronger", 0) for r in subset),
        work=sum(r[k + "work"] for r in subset),
        verify=sum(r[k + "verify"] for r in subset),
    )
    return a


def study(out, binary, previous, jobs, frozen=None):
    out.mkdir(parents=True)
    records = dataset()
    digest, old = sha(binary), sha(previous)
    with ProcessPoolExecutor(jobs) as pool:
        rows = []
        for i, row in enumerate(
            pool.map(worker, ((binary, previous, out, r, frozen) for r in records)), 1
        ):
            rows.append(row)
            if i % 25 == 0:
                print(i, "checked", flush=True)
    require(sha(binary) == digest and sha(previous) == old)
    keys = dict.fromkeys(k for r in rows for k in r)
    table = tsv([{k: r.get(k, "") for k in keys} for r in rows])
    summary = tsv(
        [
            summarize(rows, group, mode)
            for group in ("original", "short")
            for mode in ("control", "sampled", "joint", "full")
        ]
    )
    print(summary.decode())
    (out / "results.tsv").write_bytes(table)
    (out / "summary.tsv").write_bytes(summary)
    pins = {
        "binary": digest,
        "sampled_binary": old,
        "limits": LIMITS,
        "trial": TRIAL,
        "cases": len(rows),
        "sources": {
            Path(p).name: sha(Path(p)) for p in (__file__, response_proof.__file__)
        },
        "tables": {name: sha(out / name) for name in ("summary.tsv", "results.tsv")},
    }
    (out / "manifest.json").write_text(
        json.dumps(pins, sort_keys=True, indent=2) + "\n"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--sampled-binary", required=True, type=Path)
    parser.add_argument(
        "--frozen",
        type=Path,
        help="reuse short structural inputs from a previous archive",
    )
    parser.add_argument("--jobs", type=int, choices=(1, 2, 3, 4), default=2)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    previous = args.sampled_binary.resolve(strict=True)
    if args.verify:
        with tempfile.TemporaryDirectory() as work:
            fresh = Path(work) / "study"
            study(fresh, binary, previous, args.jobs, args.out)
            for name in ("results.tsv", "summary.tsv", "manifest.json"):
                require(
                    (fresh / name).read_bytes() == (args.out / name).read_bytes(), name
                )
    else:
        study(args.out, binary, previous, args.jobs, args.frozen)


if __name__ == "__main__":
    main()
