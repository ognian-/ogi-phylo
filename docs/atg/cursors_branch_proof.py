"""Issue a standalone v6 tree with joint cycle rows and ordinary dependencies."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import bundles_integer as bi
import bundles_integer_audit as auditor
import construct_records_bank as banks
import numpy as np
from construct_records import encode, require
from cursors_growth_receipt import dependencies
from scipy import sparse


def issue(a):
    old, study, recipes, _ = bi.problem(a.root, a.parent)
    labels = json.loads(a.prefix.with_suffix(".extra").read_bytes())
    d = np.load(a.prefix.with_suffix(".npz"))
    b = banks.Bank(
        667, 375, sparse.load_npz(a.prefix.with_suffix(".csr.npz")), d["B"], {}
    )
    offset = len(old.rhs)
    require(
        len(b.rhs) == offset + len(labels)
        and np.array_equal(old.rhs, b.rhs[:offset])
        and (b.rows[:offset] - old.rows).nnz == 0,
        "solution prefix",
    )
    tree = json.loads(a.tree.read_bytes())
    leaves = bi.assess(b, a.goal, tree)
    print("checked", len(leaves), flush=True)
    keep, deps = dependencies(b, bi.terms(tree), labels, offset)
    work = a.root / (a.name + "-inputs")
    bi.compact(
        a.root, work, old, study, recipes, [[i, 1] for i in sorted(keep)], a.goal
    )
    meta = json.loads((work / "mapping.json").read_bytes())
    _, items, cuts = bi.wire.parse(work / "bank.txt")
    orig = meta["basis"]
    slots = len(items)
    index = {j: i if i < slots else i + len(deps) for i, j in enumerate(orig)}
    prior = (work / "prior.txt").read_text()
    initial = int(prior.split(" weight_rows=")[1].split()[0])
    added = {}
    for j in sorted(deps):
        bonus, left, right = deps[j]
        used = []
        for t in (left, right):
            slot = index[t]
            tokens = items[slot][1].split() if slot < slots else []
            if tokens[:2] == [b"P", b"0"] and t >= 117560:
                used.append(int(tokens[2]))
            else:
                support = tuple(map(int, b.rows[t].indices))
                if support not in added:
                    added[support] = int(b.rhs[t])
                require(added[support] == b.rhs[t], "conflicting debits")
                used.append(initial + list(added).index(support))
        lo, hi = sorted(used)
        require(lo < hi, "cycle pair")
        index[j] = len(items)
        items.append((b"", f"R {bonus} {lo} {hi}".encode()))
    print("extra projections", len(added), flush=True)
    if added:
        prior = bi.rr.attach_weights(prior, added, initial)
    standard = bi.describe

    def describe(encoded):
        if not encoded.startswith(b"R "):
            return standard(encoded)
        _, bonus, left, right = encoded.decode().split()
        return f"kind=r index={bonus} n=0 d=1 terms={left}:{right}"

    with patch.object(bi, "describe", describe):
        proof = bi.render(prior, items, cuts, tree, index, a.goal)
    out = a.root / a.name
    out.mkdir(exist_ok=True)
    source = out / "source.pb"
    receipt = out / "proof.txt"
    receipt.write_text(proof)
    source.write_bytes((work / "source.pb").read_bytes())
    print("receipt", len(items), len(cuts), len(deps), len(proof), flush=True)
    result = auditor.replay(out, a.binary)
    (out / "replay.json").write_bytes(encode(result))
    require(int(result["receipt"]["lower_bound"]) == a.goal + 1, "native check")
    print("native", result["receipt"], flush=True)
    independent = auditor.audit(source, receipt)
    require(independent["lower"] == a.goal + 1, "arithmetic")
    (out / "audit.json").write_bytes(encode(independent))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("parent", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("tree", type=Path)
    cli.add_argument("name")
    cli.add_argument("binary", type=Path)
    cli.add_argument("--goal", type=int, default=626)
    issue(cli.parse_args())
