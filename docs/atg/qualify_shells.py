"""Generate the Startmat proposal, run the native certifier and replay evidence.

Only the radius, original site choices and conflict groups enter the private
proposal. Verification receives the loaded data and emitted receipt.
"""

import argparse
import json
import shutil
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from shell_replay import certify, check_shell, receipt, require, shell_plan, verify

PANEL = ROOT.parent / "ogi-phylo-results/topology-native-port.XbBPZMJT"
LIMITS = 120_000_000_000, 4 << 30, 120_000
MANIFEST = {
    "panel-private-qualified": "1b5428f648de32ebf040f77d4fcb8356de2c21238c57d7899558c87d04fa5e84",
    "panel-literal-repaired": "2ddc97e443b9b06cee763eeba5cd44197ee664f5f5b63df392d7c4ef45e99357",
}
EXCHANGE = "7aa970005e2d7883c7d66389c852abe43e3048928dace36b45e2230ca2ca83cc"


def checked(path, digest):
    require(sha256(path.read_bytes()).hexdigest() == digest, f"pin mismatch at {path}")
    return path


def inputs(panel, name):
    key = (
        "panel-literal-repaired"
        if name == "startmat-witness"
        else "panel-private-qualified"
    )
    manifest = json.loads(
        checked(panel / key / "summary.json", MANIFEST[key]).read_bytes()
    )
    (entry,) = [e for e in manifest["cases"] if e["dataset"] == name]
    base = panel / key / name
    source = checked(base / "source.pb", entry["staged_source"]["sha256"])
    proof = checked(base / "certify.stdout", entry["native"]["receipt"]["sha256"])
    witness = (
        checked(base / "witness.pb", entry["staged_witness"]["sha256"])
        if entry["witness"]
        else None
    )
    return source, proof, witness, entry


def historical_sites(panel):
    _, proof, _, entry = inputs(panel, "startmat")
    with proof.open() as f:
        old = [
            int(line.split("site=")[-1])
            for line in f
            if line.startswith("topology_certify_site S domain=complement ")
        ]
    require(len(old) == len(set(old)) == 6105, "unexpected old partition")
    return old, entry["identity"]


def proposal(panel):
    old, _ = historical_sites(panel)
    exchange = json.loads(
        checked(Path(__file__).with_name("exchange.json"), EXCHANGE).read_bytes()
    )
    sites = sorted(old + exchange["sites"])
    require(len(sites) == len(set(sites)) == 7157, "wrong partition")
    adj = defaultdict(set)
    for i, j, _ in exchange["pairs"]:
        adj[i].add(j)
        adj[j].add(i)
    groups = sorted({tuple(sorted({i} | a)) for i, a in adj.items()})
    require(
        Counter(map(len, groups)) == {2: 1073, 3: 47}
        and sum(map(len, groups)) == len(adj)
        and set(adj) <= set(sites),
        "invalid group supports",
    )
    edges = sorted(
        [i, j, 4 - len(group)] for group in groups for i, j in combinations(group, 2)
    )
    require(edges == sorted(exchange["pairs"]), "incomplete pair or triangle")
    return sites, [g + (0,) if len(g) == 2 else g for g in groups]


def stage(panel, case, owner):
    source, proof, witness, entry = inputs(panel, case)
    owner.mkdir()
    shutil.copyfile(source, owner / "source.pb")
    if witness:
        shutil.copyfile(witness, owner / "witness.pb")
    return proof, entry


def export_exchange(owner, h, rows, panel=PANEL):
    """Translate emitted groups into the standalone checker's exchange format."""
    sites = [row["site"] for row in rows["topology_certify_shell_site"]]
    groups = [
        (r["left"], r["right"], r["third"])
        for r in rows["topology_certify_shell_group"]
    ]
    support = [s for group in groups for s in group if s]
    require(
        sites == sorted(set(sites))
        and set(support) <= set(sites)
        and len(set(support)) == len(support),
        h,
    )
    check_shell(
        h,
        rows,
        sites,
        groups,
        h["shell_distinct"],
        h["shell_charges"],
        h["shell_complement"],
    )
    base = {r["site"] for r in rows["topology_certify_site"]}
    old, identity = historical_sites(panel)
    require(base == set(old), "unexpected old partition")
    for key in ("observations_sha256", "reference_sha256"):
        require(h[key] == identity[key], key)
    pairs = sorted(
        [i, j, 4 - len(group)]
        for a, b, c in groups
        for group in [(a, b, c) if c else (a, b)]
        for i, j in combinations(group, 2)
    )
    proof = {"sites": sorted(set(sites) - base), "pairs": pairs}
    restored = sorted(base - set(sites))
    if restored:
        proof["restored"] = restored
    (owner / "auto.exchange.json").write_text(json.dumps(proof) + "\n")


def selected(binary, panel, out, case, limits, supplied=None):
    automatic = supplied is None
    owner = out / (("auto-" if automatic else "") + case)
    _, entry = stage(panel, case, owner)
    witness = bool(entry["witness"])
    h, rows = certify(
        binary,
        owner,
        witness=witness,
        limits=limits,
        plan=None if automatic else shell_plan(*supplied),
    )
    if automatic:
        require(not h["plan_available"] and h["lower_bound"] > 48615, h)
        export_exchange(owner, h, rows, panel)
    else:
        check_shell(h, rows, *supplied, 31759, 11204, 9776)
        require(h["lower_bound"] == 52738, h)
    for k, x in entry["identity"].items():
        if k != "source_sha256" or not witness:
            require(h[k] == x, (k, h[k], x))
    require(
        h["upper_available"] and h["ua_available"] and h["actual_ua"] == 1,
        h,
    )
    require(
        h["upper_bound"] == (59420 if witness else 59423)
        and h["witness_pin_available"] == witness,
        h,
    )
    if witness:
        require(
            h["witness_sha256"]
            == entry["native"]["result"]["header"]["witness_sha256"],
            h,
        )
    print(
        owner.name,
        "v4 verified",
        h["lower_bound"],
        h["upper_bound"],
        "work",
        h["work"],
        flush=True,
    )


def legacy(binary, panel, out, millis):
    for case in [f"d{i}" for i in range(1, 11)] + ["startmat", "startmat-witness"]:
        owner = out / ("legacy-" + case)
        old, entry = stage(panel, case, owner)
        shutil.copyfile(old, owner / "certify.stdout")
        with old.open() as f:
            line = next(line for line in f if line.startswith("topology_certify S "))
        original = dict(x.split("=", 1) for x in line.split()[2:])
        verdict, _ = verify(
            binary,
            owner,
            witness=bool(entry["witness"]),
            limits=(LIMITS[0], entry["bytes"], millis),
        )
        for field in (
            "proof_version",
            "lower_available",
            "upper_available",
            "lower_bound",
            "upper_bound",
            "ua_available",
            "actual_ua",
            "globally_optimal",
        ):
            require(int(original[field]) == verdict[field], (case, field, verdict))
        print(
            case,
            "legacy verified",
            verdict["proof_version"],
            verdict["lower_bound"],
            verdict["upper_bound"],
            flush=True,
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "binary",
        type=Path,
        help="larch3 or, with --only extract, an automatic Startmat receipt",
    )
    parser.add_argument("output", type=Path, help="new evidence directory")
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument(
        "--work",
        type=int,
        default=LIMITS[0],
        help="work cap for each new producer and verifier (default 120000000000)",
    )
    parser.add_argument(
        "--millis",
        type=int,
        default=LIMITS[2],
        help="per-command deadline in milliseconds (default 120000)",
    )
    parser.add_argument(
        "--only",
        choices=(
            "plan",
            "extract",
            "startmat",
            "startmat-witness",
            "legacy",
            "auto",
            "auto-startmat",
            "auto-startmat-witness",
        ),
    )
    args = parser.parse_args()
    if args.millis <= 0 or args.work <= 0:
        parser.error("--millis and --work must be positive")
    out = args.output.resolve()
    out.mkdir()
    if args.only == "extract":
        export_exchange(out, *receipt(args.binary.read_text()), args.panel)
        return
    limits = args.work, LIMITS[1], args.millis
    if args.only in (None, "plan", "startmat", "startmat-witness"):
        supplied = proposal(args.panel)
        (out / "exchange.plan").write_text(shell_plan(*supplied))
        if args.only == "plan":
            return
    binary = args.binary.resolve(strict=True)
    digest = sha256(binary.read_bytes()).hexdigest()
    (out / "binary.sha256").write_text(f"{digest}  {binary}\n")
    for case in ("startmat-witness", "startmat"):
        if not args.only or args.only == case:
            selected(binary, args.panel, out, case, limits, supplied)
    if not args.only or args.only == "legacy":
        legacy(binary, args.panel, out, args.millis)
    for case in ("startmat-witness", "startmat"):
        if args.only in (None, "auto", "auto-" + case):
            selected(binary, args.panel, out, case, limits)
    checked(binary, digest)


if __name__ == "__main__":
    main()
