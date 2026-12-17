"""Audit matched d7 network and equivalent-site interventions.

Use the command transcript for parameters and the native verifier only for
receipts. The same receipt under two controls is replayed just once.
"""

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

import active_growth as history
import flow_records as flow
import reach_records as rr
from flow_records import require, sha
from foundry_growth import PINS, POINT, decode, read
from foundry_growth_target import substitute
from memory_growth import stats

ACTIVE = "c68bbe42871963dc73656fafd014dcf7661271ffd5bd68b2ce5997a256e61f70"
INPUTS = {
    "active.txt": ACTIVE,
    "base.txt": PINS["wider"],
    "points.txt": POINT,
    **history.PINS,
}
FLAGS = {
    "native/base": [],
    "native/alias": ["--equiv", "65536"],
    "growth/target": ["--connectors", "--networks", "32", "100000", "2000000"],
    "growth/equivalent": [
        "--connectors",
        "--networks",
        "32",
        "100000",
        "2000000",
        "--equiv",
        "65536",
    ],
    "native/deep": ["--connectors", "--networks", "32", "100000", "6000000"],
}


def canonical_rows(point, codes, primitives, indices):
    # Unlike a minimal edit, native discovery also chooses the lowest ID
    # among tied representatives. Rebuild that choice from the tip codes.
    classes = defaultdict(list)
    for j, key in enumerate(codes):
        classes[key].append(j)
    for sites in classes.values():
        sites.sort(key=lambda i: (point[i], i))
    for i in sorted(indices):
        _, kind, debit, n, *terms = primitives[i][1].split()
        original = [int(s) - 1 for s in terms[::2]]
        counts = Counter(codes[j] for j in original)
        new = sorted(j for key, k in counts.items() for j in classes[key][:k])
        require(
            kind == b"5" and int(n) == len(new) == len(set(new)), "equivalent width"
        )
        require(
            rr.debit(codes, tuple(new)) == int(debit) == sum(point[j] for j in new) + 1,
            "new debit",
        )
        recipe = b" ".join(
            (b"P", kind, debit, n, *(f"{j + 1} 1".encode() for j in new))
        )
        yield rr.record(dict.fromkeys(new, 1), int(debit)).encode(), recipe


def audit(root, binary, temp, deep=True):
    inputs = {k: v for k, v in INPUTS.items() if k != "bank.txt"}
    base = root / "native/base"
    primitives, cuts = decode(read(base / "base.txt", inputs["base.txt"]))
    codes = rr.columns(*rr.data(base / "source.pb"))
    point = list(map(int, read(base / "points.txt", POINT).split()[3:]))
    aliases = substitute(codes, point, primitives)
    require(set(aliases.values()) == {45235, 48566, 68553}, "substitution origins")
    expected = list(canonical_rows(point, codes, primitives, aliases.values()))
    prior = (root / "native/base/active.txt").read_text().splitlines()
    active = {int(line.split()[1]) for line in prior[1:]}
    require(len(active) == 1038, "active")
    _, specs = flow.manifest(root.parent)
    spec = next(s for s in specs if s["case"] == "d7")
    (temp / "logs").mkdir()
    replayed = {}
    results = {}
    for owner, flags in FLAGS.items():
        if owner == "native/deep" and not deep:
            continue
        p = root / owner
        config = json.loads((p / "outcome.json").read_text())
        for f, pin in inputs.items():
            read(p / f, pin)
        require(
            config["input"] == inputs
            and config["returncode"] == 0
            and not (p / "stderr").read_bytes(),
            owner,
        )
        binary_name = "networks" if owner == "growth/target" else "combined"
        read(root / "native" / binary_name, config["binary"])
        cmd = (
            [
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
            ]
            + flags
            + [
                "--compact-out",
                "compact.txt",
                "--compact-in",
                "active.txt",
                "--carry",
                "--devex",
                "--pivots",
                "8192",
                "--converge",
                "--points",
                "points.txt",
            ]
        )
        require(config["command"] == cmd, owner + " plan")
        s = stats(p)
        require(
            s["work"]
            == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
            and s["work"] <= 240000000000,
            owner + " meter",
        )
        require(
            s["pivots"] == 8192
            and s["solves"] == s["point_initial"] == 1
            and not s["converged"],
            owner + " solve",
        )
        proof = sha((p / "proof.txt").read_bytes())
        if proof not in replayed:
            replayed[proof] = flow.verify(
                root, binary, temp, spec, owner, inputs["source.pb"], proof
            )
        verified = replayed[proof]
        require(
            s["published"]
            and s["lower"] == verified["lower"]
            and s["pack_n"] * int(verified["hybrid_denominator"])
            == s["pack_d"] * int(verified["hybrid_numerator"]),
            owner + " packing",
        )
        q, k = decode((p / "bank.txt").read_bytes())
        changes = {}
        extras = q[len(primitives) :]
        require(k == cuts and len(q) >= len(primitives), owner + " cuts")
        for i, (before, after) in enumerate(zip(primitives, q)):
            if before == after:
                continue
            r, t = before[0].split(), before[1].split()
            u, v = after[0].split(), after[1].split()
            require(
                t[1] in (b"5", b"6")
                and v[1] == b"7"
                and r[2:] == u[2:]
                and t[3:] == v[3:]
                and r[1] == t[2]
                and u[1] == v[2],
                owner + " recipe",
            )
            bill = sum(point[int(j) - 1] for j in v[4::2])
            require(bill >= int(v[2]) > int(t[2]), owner + " exclusion")
            changes[i] = int(v[2]) - int(t[2])
        require(
            len(changes) == s.get("network_raised", 0)
            and sum(changes.values()) == s.get("network_extra", 0),
            owner + " network changes",
        )
        eq = "--equiv" in flags
        require(
            extras == (expected if eq else []) and s["point_live"] == int(not eq),
            owner + " alias rows",
        )
        require(
            s["active_rows"] == len(active) + len(extras), owner + " restricted bank"
        )
        results[owner] = {
            "proof": proof,
            "rows": len(q) + len(k),
            "new": len(extras),
            "active_upgrades": sorted(active.intersection(changes)),
            "upgrade_histogram": dict(Counter(changes.values())),
            "lower": s["lower"],
            "work": s["work"],
            "pack_n": s["pack_n"],
            "pack_d": s["pack_d"],
            "stops": s.get("network_stops", 0),
            "capped": s.get("network_capped", 0),
            "probes": s.get("network_probes", 0),
        }
        print(owner, results[owner], flush=True)
    for a, b in (
        ("native/base", "growth/target"),
        ("native/alias", "growth/equivalent"),
    ):
        require(results[a]["proof"] == results[b]["proof"], "matching receipt")
    return {"runs": results, "verifications": replayed}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--record", action="store_true")
    cli.add_argument("--short", action="store_true")
    args = cli.parse_args()
    root = args.root.resolve()
    with TemporaryDirectory() as td:
        summary = audit(
            root,
            (args.binary or root / "native/combined").resolve(),
            Path(td),
            not args.short,
        )
    if not args.short:
        path = root / "native/verified.json"
        if args.record:
            with path.open("x") as f:
                json.dump(summary, f, indent=2, sort_keys=True)
        require(
            json.loads(path.read_text()) == json.loads(json.dumps(summary)),
            "verification ledger",
        )
