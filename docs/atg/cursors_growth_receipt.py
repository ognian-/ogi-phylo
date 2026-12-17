"""Issue and optionally replay an exact v5 price on ordinary and paired supports."""

import argparse
import json
import re
import subprocess
from math import ceil
from pathlib import Path
from tempfile import TemporaryDirectory

import bundles_integer as bi
import construct_records_bank as banks
import construct_records_pack as pack
import native_hybrid
import numpy as np
from construct_points import describe
from construct_records import encode, require, sha
from reach_records import attach_weights
from scipy import sparse


def attach(prior, obj, cycles):
    """Insert paired rows after primitives. None of the rounded rows uses a pair."""
    receipt = native_hybrid.attach(prior, obj)
    lines = receipt.splitlines(True)
    begin = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify S ")
    )
    end = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify_end S ")
    )
    count = int(re.search(r"hybrid_rows=(\d+)", lines[begin])[1])
    start = end - count
    require(
        all(row.startswith("topology_certify_hybrid S ") for row in lines[start:end]),
        "hybrid payload",
    )
    pos = next((i for i in range(start, end) if " kind=g " in lines[i]), end)
    items = []
    for bonus, left, right, n, d in cycles:
        require(0 <= left < right and bonus > 0 and n > 0 and d > 0, "cycle payload")
        items.append(
            f"topology_certify_hybrid S ordinal={pos - start + len(items)} kind=r index={bonus} n={n} d={d} terms={left}:{right}\n"
        )
    for i in range(pos, end):
        lines[i] = lines[i].replace(
            f"ordinal={i - start} ", f"ordinal={i - start + len(items)} "
        )
    lines[begin] = lines[begin].replace(
        f"hybrid_rows={count} ", f"hybrid_rows={count + len(items)} "
    )
    lines[pos:pos] = items
    return "".join(lines)


def dependencies(b, rows, proofs, offset):
    keep = set()
    deps = {}
    for i in rows:
        if i < offset:
            keep.add(i)
            continue
        l, r, bonus, L, R, left, right = proofs[i - offset]
        require(
            0 <= l < offset and 0 <= r < offset and l != r and bonus > 0,
            "cycle operands",
        )
        for j, value, support in ((l, L, left), (r, R, right)):
            row = b.rows[j]
            require(
                b.rhs[j] == value > 0
                and 2 <= len(support) <= 32
                and sorted(set(support)) == support
                and row.indices.tolist() == support
                and (row.data == 1).all(),
                "weight mismatch",
            )
        require(
            (b.rows[l] + b.rows[r] - b.rows[i]).nnz == 0 and b.rhs[i] == L + R + bonus,
            "cycle mismatch",
        )
        keep.update((l, r))
        deps[i] = (bonus, l, r)
    return keep, deps


def emit(a):
    old, s, recipes, _ = bi.problem(a.out.parent, a.parent)
    d = np.load(str(a.solution) + ".npz")
    A = sparse.load_npz(str(a.solution) + ".csr.npz")
    labels = json.loads(a.dependencies.read_text())
    b = banks.Bank(old.sites, old.base, A, d["B"], old.labels)
    offset = len(old.rhs)
    require(
        len(b.rhs) == offset + len(labels)
        and np.array_equal(old.rhs, b.rhs[:offset])
        and (b.rows[:offset] - old.rows).nnz == 0,
        "solution prefix",
    )
    active = d["active"]
    require(
        len(np.unique(active)) == len(active)
        and min(active) >= 0
        and max(active) < len(b.rhs),
        "row IDs",
    )
    y = np.zeros(len(b.rhs))
    y[active] = d["y"]
    rows, masses = pack.active(b, y)
    payments = pack.clip(rows, masses)
    total = pack.hybrid.exact(b.base, {i: (*rows[i], m) for i, m in payments.items()})[
        0
    ]
    keep, deps = dependencies(b, payments, labels, offset)
    print("charge", total, ceil(total), len(payments), len(deps), flush=True)
    require(total > 625, "no improvement")
    # Reuse the branch packer only to materialize a smaller structural prior
    # and map its ordinary projection weights. Its temporary branch is unused.
    with TemporaryDirectory() as folder:
        temp = Path(folder)
        bi.compact(
            a.out.parent,
            temp,
            old,
            s,
            recipes,
            [[i, 1] for i in sorted(keep)],
            ceil(total) - 1,
        )
        mapping = json.loads((temp / "mapping.json").read_text())
        prior = (temp / "prior.txt").read_text()
        source = (temp / "source.pb").read_bytes()
        keys, divisors = pack.names(temp / "bank.txt")
    index = {j: i for i, j in enumerate(mapping["basis"])}
    count = int(prior.split(" weight_rows=")[1].split()[0])
    extra = {}

    def ingredient(row):
        t, j = keys[index[row]]
        if t == "w":
            return j
        # A site-only shape or structural primitive must be re-proved as
        # a standalone network before it can earn any paired premium.
        key = tuple(map(int, b.rows[row].indices))
        extra.setdefault(key, int(b.rhs[row]))
        require(extra[key] == b.rhs[row], "new projection debit conflict")
        return count + list(extra).index(key)

    terms = []
    cycles = []
    for i, value in payments.items():
        if i in deps:
            bonus, l, r = deps[i]
            lo, hi = sorted(ingredient(j) for j in (l, r))
            cycles.append([bonus, lo, hi, value.numerator, value.denominator])
        else:
            j = index[i]
            price = value * divisors[j]
            terms.append([*describe(keys[j]), price.numerator, price.denominator])
    obj = {"total": str(total), "endpoint": ceil(total), "terms": terms}
    if extra:
        prior = attach_weights(prior, extra, count)
    receipt = attach(prior, obj, cycles)
    a.out.mkdir(exist_ok=False)
    (a.out / "proof.txt").write_text(receipt)
    (a.out / "source.pb").write_bytes(source)
    (a.out / "solution.json").write_bytes(
        encode(
            {
                **obj,
                "cycles": cycles,
                "mapping": mapping["basis"],
                "paid": sorted(payments),
            }
        )
    )
    (a.out / "verify.l3").write_text(
        'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,480000);\n'
    )
    print(sha(receipt.encode()), flush=True)
    if a.binary:
        run = subprocess.run(
            [
                a.binary.resolve(),
                "--script-mode",
                "submission",
                "--script",
                "verify.l3",
            ],
            check=False,
            cwd=a.out,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        (a.out / "verify.log").write_bytes(run.stdout)
        print(run.stdout.decode(), flush=True)
        require(
            run.returncode == 0
            and b"accepted=1" in run.stdout
            and f"lower_bound={ceil(total)} ".encode() in run.stdout,
            "native verification failed",
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("parent", type=Path)
    cli.add_argument("solution", type=Path)
    cli.add_argument("dependencies", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path)
    emit(cli.parse_args())
