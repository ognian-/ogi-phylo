"""Issue a v6 tree with pair, triple, fiber and hidden-projection dependencies."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import bundles_integer as bi
import bundles_integer_audit as auditor
import construct_records_bank as banks
import numpy as np
from construct_records import encode, require
from scipy import sparse
from stitches_branch_price import claim, weighted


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
    ids = bi.terms(tree)
    if a.cover is not None:
        ids.update(json.loads(a.cover.read_bytes())["selected"])
    keep = {i for i in ids if i < offset}
    deps = {}
    for i in sorted(ids - keep):
        record = labels[i - offset]
        kind, sets, costs, bonus, subset = weighted(record)
        cols, debit = claim(record)
        expect = np.bincount(cols, minlength=b.columns)
        require(
            np.array_equal(expect, b.rows[i].toarray()[0]) and debit == b.rhs[i],
            "inconsistent charge",
        )
        deps[i] = (kind, bonus, dict(zip(map(tuple, sets), costs, strict=True)), subset)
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
    weights = {}
    # Each support is independently certified as one unit projection. If
    # several claims use the same support, the strongest requested debit
    # suffices for all of them. The native checker establishes that debit.
    for j in sorted(deps):
        kind, bonus, parents, subset = deps[j]
        used = []
        for support, cost in parents.items():
            weights.setdefault(support, initial + len(weights))
            added[support] = max(added.get(support, 0), cost)
            used.append(weights[support])
        index[j] = len(items)
        order = [used[0], *sorted(used[1:])] if kind in ("u", "f") else sorted(used)
        if kind == "h":
            order.extend(k + 1 for k in subset)
        items.append((b"", f"R {kind} {bonus} {' '.join(map(str, order))}".encode()))
    prior = bi.rr.attach_weights(prior, added, initial)
    standard = bi.describe

    def describe(encoded):
        if not encoded.startswith(b"R "):
            return standard(encoded)
        if encoded.startswith(b"R w "):
            return f"kind=w index={encoded.decode().split()[-1]} n=0 d=1"
        _, kind, bonus, left, right, *tail = encoded.decode().split()
        terms = ",".join(f"{left}:{j}" for j in [right, *tail])
        return f"kind={kind} index={bonus} n=0 d=1 terms={terms}"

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
    cli.add_argument("--cover", type=Path)
    cli.add_argument("--goal", type=int, default=627)
    issue(cli.parse_args())
