"""Issue a d7 receipt from sparse all-tip proposals and the checked native bank."""

import argparse
import json
from collections import Counter
from fractions import Fraction
from math import ceil
from pathlib import Path

import construct_points
import construct_points_check as checker
import construct_records_bank as banks
import construct_records_pack as records
import native_hybrid
import numpy as np
import response_proof
from construct_records import encode, history, require, sha
from resume_records import inputs


def materialize(folder, proposal, dst):
    data = json.loads(proposal.read_bytes())
    original = (folder / "prior.txt").read_text()
    lines = original.splitlines(True)
    rows = [
        i
        for i, line in enumerate(lines)
        if line.startswith("topology_certify_weight_row S ")
    ]
    count = len(rows)
    require(f"weight_rows={count} " in original, "weight bank header")
    where = rows[-1] + 1
    while lines[where].startswith(
        ("topology_certify_weight_site ", "topology_certify_weight_component ")
    ):
        where += 1

    obs, ref = checker.observations("d7")
    heads = (folder / "bank.txt").read_text().splitlines()
    header = heads[0].split()
    n, k = map(int, header[-2:])
    weights = data["weights"]
    require(
        len(weights) == n + k and len(heads) == 1 + 2 * (n + k), "selection dimensions"
    )
    updates, additions, recipes, masses = [], [], [], []
    for ix, (row, h, w) in enumerate(data["extra"], count):
        require(
            row == sorted(set(row))
            and 2 <= len(row) <= 32
            and 0 <= row[0] <= row[-1] < len(ref),
            "projection shape",
        )
        columns = [(ref[j], *(a.get(j + 1, ref[j]) for a in obs)) for j in row]
        distinct = len(set(zip(*columns, strict=True)))
        floor = sum(len(set(s)) - 1 for s in columns)
        require(0 < h == distinct - 1 - floor, "all-terminal price")
        updates.append(
            f"topology_certify_weight_row S ordinal={ix} count={len(row)} kind=0 left=0 right=0 witness=0 numerator={h} denominator=1\n"
        )
        for i, j in enumerate(row):
            updates.append(
                f"topology_certify_weight_site S row={ix} ordinal={i} site={j + 1} numerator=1 denominator=1\n"
            )
        additions.append(f"R {h} 1 {len(row)} " + " ".join(f"{j} 1" for j in row))
        recipes.append(f"P 0 {ix} 0")
        masses.append(w)
    require(additions, "empty selection")
    lines[where:where] = updates
    text = "".join(lines).replace(
        f"weight_rows={count} ", f"weight_rows={count + len(masses)} "
    )
    # Preserve the ordinal of every prior primitive, including each cut ingredient.
    header[-2] = str(n + len(masses))
    path = dst / "bank.txt"
    path.write_text(
        "\n".join(
            [
                " ".join(header),
                *heads[1 : 1 + n],
                *additions,
                *heads[1 + n : 1 + 2 * n + k],
                *recipes,
                *heads[1 + 2 * n + k :],
                "",
            ]
        )
    )
    return path, text, np.array(weights[:n] + masses + weights[n:])


def charge(path, weights):
    """Round and suppress overdrawn masses before exact arithmetic. No modular credit."""
    bank = banks.load(path)
    keys, divisors = records.names(path)
    active, masses = records.active(bank, weights)
    safe = records.clip(active, masses)
    total = records.hybrid.exact(
        bank.base, {i: (*active[i], m) for i, m in safe.items()}
    )[0]
    selected = Counter()
    for i, m in safe.items():
        selected[keys[i]] += divisors[i] * m
    return {
        "total": str(total),
        "prime": 0,
        "bonus": "0",
        "endpoint": ceil(total),
        "terms": [
            [*construct_points.describe(key), m.numerator, m.denominator]
            for key, m in selected.items()
        ],
    }


def issue(q, tag, proposal, binary, bank):
    src = q / "bridge" / bank
    out = q / "bridge" / tag
    dst = out / "d7"
    dst.mkdir(parents=True, exist_ok=True)
    (out / "logs").mkdir(exist_ok=True)
    (out / "proposal.json").write_bytes(proposal.read_bytes())
    path, text, weights = materialize(src, proposal, dst)
    obj = charge(path, weights)
    print(tag, obj["total"], obj["endpoint"], flush=True)
    require(Fraction(obj["total"]) > 4217, "no stronger packing")
    (dst / "solution.json").write_bytes(encode(obj))
    proof = native_hybrid.attach(text, obj).encode()
    source = (src / "source.pb").read_bytes()
    (dst / "proof.txt").write_bytes(proof)
    (dst / "source.pb").write_bytes(source)
    result = history.verify(
        out, binary, out, inputs(q.parent)["d7"], "d7", sha(source), sha(proof)
    )
    checked = response_proof.audit(dst / "source.pb", dst / "proof.txt")
    require(
        result["lower"] == checked["lower"] == obj["endpoint"], "independent replay"
    )
    (dst / "checked.json").write_bytes(encode({"receipt": result, "audit": checked}))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("tag")
    cli.add_argument("proposal", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--bank", default="d7fromstar")
    args = cli.parse_args()
    q = args.archive.resolve()
    issue(
        q,
        args.tag,
        args.proposal,
        args.binary.resolve() if args.binary else q / "proof/install/bin/larch3",
        args.bank,
    )
