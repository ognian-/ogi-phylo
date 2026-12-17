"""Hold the active row IDs fixed while changing the 93 network prices."""

import argparse
import json
from collections import defaultdict
from dataclasses import replace
from fractions import Fraction
from pathlib import Path

import construct_counter_ceiling as caps
import construct_records_bank as banks
from construct_records import encode, require, sha
from foundry_growth import PINS, active_wire, decode, fit, prior, read, save, verify
from foundry_native import ACTIVE
from memory_growth import stats

PRICES = {
    "base": PINS["wider"],
    "deep": "ab51b43536a8e4c36b8b14b302f51c69cf44266073212dcfef613eff3ac028ce",
    "alias": "ebe77f5a1d62321a4c33378f2fbe82aec7fa1f260133c7a6d31c0b7d573a53a5",
}
CAP = "b0c49a45bb8411c498af84a28e3e4e6875a06686ae4b17c1e5b293c7d306d9ed"


def pair(root, check):
    unpriced = read(root / "base/bank.txt", PRICES["base"])
    upgraded = read(root / "deep/bank.txt", PRICES["deep"])
    a, c = decode(unpriced)
    b, d = decode(upgraded)
    changes = {i for i, (l, r) in enumerate(zip(a, b, strict=True)) if l != r}
    old = read(root / "base/active.txt", ACTIVE)
    keys = {int(row.split()[1]) for row in old.splitlines()[1:]}
    require(
        c == d
        and len(changes) == 93
        and all(
            b[i][1].startswith(b"P 7 ")
            and a[i][0].split()[2:] == b[i][0].split()[2:]
            and int(b[i][0].split()[1]) == 1 + int(a[i][0].split()[1])
            for i in changes
        ),
        "network support",
    )
    require(
        active_wire(unpriced, keys) == old
        and len(keys) == 1038
        and not (keys & changes),
        "historic working set",
    )
    for mode, bank in (("base", unpriced), ("deep", upgraded)):
        save(root / mode / "forced.txt", active_wire(bank, keys | changes), check)
    return keys, changes


def compare(root, check):
    keys, changes = pair(root, True)
    scores = {}
    old = json.loads(read(prior(root) / "wider/cap-full.json", CAP))
    expected = old["denominator"]
    prices = old["prices"]
    require(expected == 2 and old["bank"] == PINS["wider"], "historical full cover")
    for mode, pin in PRICES.items():
        read(root / mode / "bank.txt", pin)
        bank = banks.load(root / mode / "bank.txt")
        if mode == "base":
            require(caps.validate(bank, expected, prices) == 4245, "historical cover")
        x = dict(prices)
        missed = [
            i
            for i, (rhs, r) in enumerate(caps.equations(bank))
            if sum(x.get(c, 0) * v for c, v in r) < expected * rhs
        ]
        print(mode, "full cover misses", missed[:8], len(missed), flush=True)
        active = keys
        focus = changes
        if mode == "alias":
            boundary = 70576
            focus = set(range(boundary, boundary + 3))
            active = {i + 3 if i >= boundary else i for i in keys} | focus
        for rule, selected in (("old", active), ("forced", active | changes)):
            if rule == "old" and mode == "deep":
                continue
            if rule == "forced" and mode == "alias":
                continue
            idx = sorted(selected)
            masked = replace(bank, rows=bank.rows[idx], rhs=bank.rhs[idx])
            path = root / mode / (rule + "-value.json")
            rec = json.loads(path.read_bytes())["certificate"] if check else fit(masked)
            lo, hi = verify(masked, rec)
            paid = [idx[i] for i, n, _ in rec["multipliers"] if n and idx[i] in focus]
            row = {
                "bank": pin,
                "count": len(idx),
                "lower": str(lo),
                "upper": str(hi),
                "paid": paid,
                "full_cover_misses": missed,
            }
            save(path, encode({**row, "certificate": rec}), check)
            scores[mode + "/" + rule] = row
            print(mode, rule, len(idx), float(lo), float(hi), len(paid), flush=True)
    save(root / "values.json", encode(scores), check)


def warm(root, check):
    # Keep both the lifted active ordinals and the restart byte-identical.
    # The original restricted packing uses no row repriced by the experiment.
    keys, changes = pair(root, True)
    idx = sorted(keys)
    src = json.loads((root / "base/old-value.json").read_bytes())["certificate"]
    mass = [[idx[j], n, d] for j, n, d in src["multipliers"]]
    require(not any(i in changes for i, n, d in mass), "repriced input")
    for mode in ("base", "deep"):
        bank = banks.load(root / mode / "bank.txt")
        # A cover is specific to the restricted rows. Pass only packing
        # multipliers to native WARM1, which rechecks all capacities.
        hint = {"bank": PRICES[mode], "certificate": {"multipliers": mass}}
        require(len(bank.rhs) == 71086, "ordinal domain")
        save(root / mode / "caps.json", encode(hint), check)


def paid_networks(folder, changes):
    p, _ = decode((folder / "bank.txt").read_bytes())
    network = {}
    for i in changes:
        _, kind, debit, _n, *terms = p[i][1].split()
        if kind == b"7":
            network[(tuple(map(int, terms[::2])), int(debit))] = i
    labels = defaultdict(list)
    bills = {}
    mass = {}
    with (folder / "proof.txt").open() as f:
        for line in f:
            if not line.startswith(
                (
                    "topology_certify_weight_row S ",
                    "topology_certify_weight_site S ",
                    "topology_certify_hybrid S ",
                )
            ):
                continue
            tag, _, *fields = line.split()
            row = dict(v.split("=", 1) for v in fields)
            if tag.endswith("_row") and row["kind"] == "0":
                bills[int(row["ordinal"])] = int(row["numerator"])
            elif tag.endswith("_site"):
                labels[int(row["row"])].append(int(row["site"]))
            elif tag.endswith("_hybrid") and row["kind"] == "w" and int(row["n"]):
                mass[int(row["index"])] = Fraction(int(row["n"]), int(row["d"]))
    result = {}
    for j, w in mass.items():
        if j in bills and (key := (tuple(labels[j]), bills[j])) in network:
            result[network[key]] = str(w)
    return result


def report(root, check):
    _, changes = pair(root, True)
    report = {}
    for tag in ("forced-base", "forced-deep", "warm-base", "warm-deep"):
        phase, mode = tag.split("-")
        folder = root / tag
        meta = json.loads((folder / "outcome.json").read_bytes())
        audit = json.loads((folder / "checked.json").read_bytes())
        s = stats(folder)
        require(
            meta["binary"]
            == audit["verifier"]
            == sha((root / "combined").read_bytes()),
            "executable",
        )
        require(
            audit["bank"] == PRICES[mode]
            and audit["bank"] == sha((folder / "bank.txt").read_bytes()),
            "bank",
        )
        for file, pin in meta["input"].items():
            read(folder / file, pin)
        require(
            (folder / "active.txt").read_bytes()
            == (root / mode / "forced.txt").read_bytes(),
            "retained ordinals",
        )
        require(s["point_live"] == 1 and s["active_rows"] == 1131, "fixed point")
        v = audit["native"]
        require(
            s["lower"] == v["lower"] == audit["audit"]["lower"]
            and v["proof_sha256"] == sha((folder / "proof.txt").read_bytes()),
            "receipt",
        )
        w = Fraction(int(v["hybrid_numerator"]), int(v["hybrid_denominator"]))
        if phase == "forced":
            require(
                s["pivots"] == 8192
                and not s["converged"]
                and w == Fraction(s["pack_n"], s["pack_d"]),
                "cold charge",
            )
        else:
            require(
                s["pivots"] == 1
                and s["warm_used"]
                and w == Fraction(s["warm_n"], s["warm_d"]),
                "warm charge",
            )
        # All changed rows gained exactly one unit on identical integer
        # coefficients. No cut changed. At fixed feasible multipliers this
        # leaves precisely the sum of those weights as the price effect.
        masses = paid_networks(folder, changes)
        delta = sum(map(Fraction, masses.values()), Fraction(0))
        report[tag] = {
            "charge": str(w),
            "lower": v["lower"],
            "work": s["work"],
            "proof": v["proof_sha256"],
            "network_masses": masses,
            "price_effect": str(delta),
            "old_charge": str(w - delta),
        }
        print(tag, report[tag], flush=True)
    require(
        (root / "warm-base/warm.txt").read_bytes()
        == (root / "warm-deep/warm.txt").read_bytes(),
        "common warm slate",
    )
    save(root / "forced.json", encode(report), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--stage", action="store_true")
    cli.add_argument("--warm", action="store_true")
    cli.add_argument("--report", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    if args.report:
        report(args.root, args.check)
    elif args.warm:
        warm(args.root, args.check)
    elif args.stage:
        pair(args.root, args.check)
    else:
        compare(args.root, args.check)
