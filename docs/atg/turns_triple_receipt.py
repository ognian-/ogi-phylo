"""Publish a d10 fractional LP as a v5 receipt, with optional matched pair replacement."""

import argparse
import json
from collections import Counter
from itertools import combinations
from math import ceil
from pathlib import Path
from tempfile import TemporaryDirectory

import active_parity as ap
import bundles_integer as bi
import construct_records_pack as pack
import numpy as np
import reach_records as rr
from bundles_integer_audit import replay
from construct_points import describe
from construct_records import encode, require
from cursors_cover_triples import nullity
from cursors_dual_search import expand
from cursors_growth_receipt import attach
from response_proof import audit
from turns_branch import load


def attach_triples(receipt, triples):
    # The existing rounded terms point only at prior primitives.
    lines = receipt.splitlines(True)
    (begin,) = [i for i, z in enumerate(lines) if z.startswith("topology_certify S ")]
    (end,) = [i for i, z in enumerate(lines) if z.startswith("topology_certify_end S ")]
    n = int(lines[begin].split(" hybrid_rows=")[1].split()[0])
    start = end - n
    require(
        all(z.startswith("topology_certify_hybrid S ") for z in lines[start:end]),
        "hybrid terms",
    )
    pos = next((i for i in range(start, end) if " kind=g " in lines[i]), end)
    items = []
    for bonus, a, b, c, p, q in triples:
        require(0 <= a < b < c and min(bonus, q) > 0 and p >= 0, "triple")
        items.append(
            f"topology_certify_hybrid S ordinal={pos - start + len(items)} kind=t index={bonus} n={p} d={q} terms={a}:{b},{a}:{c}\n"
        )
    for i in range(pos, end):
        lines[i] = lines[i].replace(
            f"ordinal={i - start} ", f"ordinal={i - start + len(items)} "
        )
    lines[begin] = lines[begin].replace(
        f"hybrid_rows={n} ", f"hybrid_rows={n + len(items)} "
    )
    lines[pos:pos] = items
    return "".join(lines)


def emit(args):
    root = args.out.parent
    old, s, recipes, _ = bi.problem(root, args.parent)
    offset = len(old.rhs)
    print("base", offset, flush=True)
    b, d = load(args.bank)
    labels = json.loads(args.bank.with_suffix(".extra").read_text())
    if args.fit:
        extra = json.loads(args.fit.with_suffix(".json").read_text())
        labels.extend(extra)
        b = expand(
            b, [(sorted(j for a in ss for j in a), sum(ds) + r) for ss, ds, r in extra]
        )
        d = np.load(args.fit.with_suffix(".npz"))
    require(
        offset + len(labels) == len(b.rhs)
        and np.array_equal(old.rhs, b.rhs[:offset])
        and (b.rows[:offset] - old.rows).nnz == 0,
        "solution prefix",
    )
    active = d["active"]
    require(
        len(set(active)) == len(active)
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
    direct = [i for i in payments if i < offset]
    print("clipped", total, len(payments), len(direct), flush=True)
    with TemporaryDirectory() as name:
        temp = Path(name)
        bi.compact(
            root,
            temp,
            old,
            s,
            recipes,
            [[i, 1] for i in sorted(direct)],
            ceil(total) - 1,
        )
        mapping = json.loads((temp / "mapping.json").read_text())
        prior = (temp / "prior.txt").read_text()
        source = (temp / "source.pb").read_bytes()
        keys, divisors = pack.names(temp / "bank.txt")
    index = {j: i for i, j in enumerate(mapping["basis"])}
    count = int(prior.split(" weight_rows=")[1].split()[0])
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(root.resolve().parents[1]) / "source.pb")),
        dtype=np.uint8,
    )
    require(
        source == (ap.inputs(root.resolve().parents[1]) / "source.pb").read_bytes(),
        "source",
    )
    extra = {}
    rank_labels = {}
    fees = Counter()
    terms = []
    reduction = 0
    replaced = []

    def ingredient(ss, ds):
        k = tuple(ss)
        require(
            1 <= len(ss) <= 32
            and sorted(set(ss)) == ss
            and 0 <= min(ss) <= max(ss) < 667
            and ds > 0,
            "projection support",
        )
        require(extra.setdefault(k, ds) == ds, "projection debit conflict")
        j = count + list(extra).index(k)
        if j not in rank_labels:
            rank_labels[j] = (
                np.unique(raw[ss].T, axis=0, return_inverse=True)[1]
                .reshape(-1)
                .tolist()
            )
        return j

    for i, value in payments.items():
        if i < offset:
            j = index[i]
            price = value * divisors[j]
            terms.append([*describe(keys[j]), price.numerator, price.denominator])
            continue
        row = labels[i - offset]
        if len(row) == 7:
            _, _, r, l, m, a, b1 = row
            parts, ds = [a, b1], [l, m]
        else:
            parts, ds, r = row
        require(
            1 <= len(parts) == len(ds) <= 3 and (r > 0 if len(parts) > 1 else r == 0),
            "recipe",
        )
        require(
            dict(Counter(j for group in parts for j in group)) == rows[i][0]
            and sum(ds) + r == rows[i][1],
            "solution row",
        )
        ids = tuple(
            sorted(ingredient(a, due) for a, due in zip(parts, ds, strict=True))
        )
        require(len(set(ids)) == len(ids), "distinct projections")
        if len(ids) < 3 or not args.replace:
            fees[ids, r] += value
            continue
        # Maximize pair bonus under the very same three unit capacities.
        pairs = list(combinations(ids, 2))
        ranks = [
            nullity(
                (1 << x) | (1 << (300 + y))
                for x, y in zip(rank_labels[u], rank_labels[v], strict=True)
            )
            for u, v in pairs
        ]
        if 2 * max(ranks) >= sum(ranks):
            pair = pairs[ranks.index(max(ranks))]
            if max(ranks):
                fees[pair, max(ranks)] += value
                fees[tuple(sorted(set(ids) - set(pair))), 0] += value
            else:
                for j in ids:
                    fees[(j,), 0] += value
            delta = value * (r - max(ranks))
        else:
            for pair, rp in zip(pairs, ranks, strict=True):
                require(rp > 0, "positive pair")
                fees[pair, rp] += value / 2
            delta = value * (2 * r - sum(ranks)) / 2
        replaced.append([i, r, ranks, str(value), str(delta)])
        reduction += delta
    cycles = []
    triples = []
    for (ids, r), value in sorted(fees.items()):
        if len(ids) == 1:
            terms.append(["w", ids[0], value.numerator, value.denominator])
        else:
            (cycles if len(ids) == 2 else triples).append(
                [r, *ids, value.numerator, value.denominator]
            )
    total -= reduction
    obj = {"total": str(total), "endpoint": ceil(total), "terms": terms}
    prior = rr.attach_weights(prior, extra, count)
    receipt = attach_triples(attach(prior, obj, cycles), triples)
    print(
        "receipt",
        total,
        float(total),
        len(terms),
        len(cycles),
        len(triples),
        "loss",
        str(reduction),
        flush=True,
    )
    out = args.out
    out.mkdir(exist_ok=False)
    (out / "proof.txt").write_text(receipt)
    (out / "source.pb").write_bytes(source)
    (out / "solution.json").write_bytes(
        encode(
            {
                **obj,
                "cycles": cycles,
                "triples": triples,
                "replacements": replaced,
                "loss": str(reduction),
                "mapping": mapping["basis"],
                "paid": sorted(payments),
            }
        )
    )
    (out / "verify.l3").write_text(
        'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,480000);\n'
    )
    report = replay(out, args.binary)
    grade = audit(out / "source.pb", out / "proof.txt")
    require(
        grade["lower"] == int(report["receipt"]["lower_bound"]) == ceil(total), "replay"
    )
    (out / "replay.json").write_bytes(encode(dict(report, audit=grade)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("parent", type=Path)
    cli.add_argument("bank", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--fit", type=Path)
    cli.add_argument("--replace", action="store_true")
    emit(cli.parse_args())
