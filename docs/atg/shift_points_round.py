"""Refit the two weaker d1 completions with rounded consequences only."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import construct_points as c
import construct_records_pack as records
import phase_points_residue as residues
import shift_points as study
from flow_records import require, sha


def run(args, choice):
    folder = args.out / f"round{choice}"
    bank = args.fixtures / f"release/choice{choice}.learned.5.all/bank.txt"
    keys, _ = records.names(bank)
    baseline = set(records.names(study.source("d1"))[0])
    extra = set(keys) - baseline
    pool = list(study.pool("d1"))
    require(extra == {pool[j] for j in (39, 43, 45, 47, choice)}, "unexpected raw rows")
    if not args.check:
        base, rows, decode = residues.restore(c.ROOT, "d1")
        for key in keys:
            decode(*c.describe(key))
        require(set(rows) == set(keys), "wrong initial bank")
        for j in range(3):
            z, m, prices = c.pack_lp(rows, base)
            obj = c.charge(rows, base, m)
            print(choice, j, len(rows), z, obj["bonus"], obj["endpoint"], flush=True)
            if obj["endpoint"] > 11006:
                break
            rows.update(c.tableau.reduce(rows, prices, 510901 + j))
            c.pack.flow_bank.cuts(rows, prices, 740100 + j)
        require(obj["endpoint"] == 11007, "cut search unresolved")
        (folder / "logs").mkdir(parents=True)
        (folder / "d1").mkdir()
        c.publish(SimpleNamespace(out=folder, binary=args.binary), "d1", obj)
    source, receipt = (folder / "d1" / k for k in ("source.pb", "proof.txt"))
    if args.check:
        with TemporaryDirectory() as d:
            out = Path(d)
            (out / "logs").mkdir()
            check = c.pack.history.verify(
                folder,
                args.binary,
                out,
                c.pack.bank.spec_for("d1"),
                "d1",
                sha(source.read_bytes()),
                sha(receipt.read_bytes()),
            )
        audit = c.pack.response_proof.audit(source, receipt)
        require(check["lower"] == audit["lower"] == 11007, "replay")
        require(
            json.loads((folder / "d1/checked.json").read_bytes())
            == {"receipt": check, "audit": audit},
            "changed ledger",
        )
    _, proof = c.points.receipt(receipt.read_text())
    order = []
    for row in proof["topology_certify_hybrid"]:
        order.append(c.recipe(row, order))
    new = set(order) - baseline
    require({k for k in new if k[0] != "g"} == extra, "changed primitive support")
    if args.check:
        require(all(k[1][0] == 2 for k in new - extra), "expected divisor-two cuts")
    print(
        choice,
        "added primitive recipes",
        len(extra),
        "added rounded recipes",
        len(new) - len(extra),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("fixtures", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.binary = args.binary.resolve()
    for choice in (20, 58):
        run(args, choice)
