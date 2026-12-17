"""Reconstruct v6 boxes and all integer-scaled rows from source and receipt.

This is an independent arithmetic audit on the ordinary premises checked by
the native verifier. It never uses the generating LP, compact bank or mappings.
"""

import argparse
import subprocess
from collections import Counter, defaultdict
from fractions import Fraction
from math import lcm
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof as rp
from construct_records import encode, history, require, sha


def terms(row):
    return [tuple(map(int, t.split(":"))) for t in row.get("terms", "").split(",") if t]


def reconstruct(source, proof):
    graph = rp.native(source)
    raw, *_ = rp.parse_tree(graph)
    header, data = rp.receipt(proof.read_text())
    rp.check_identity(header, raw, graph.reference, graph.reference_id)
    obs = [{s: (1, 2, 4, 8).index(v) for s, v in row} for _, row in sorted(raw.items())]
    ref = [b"ACGT".index(v) for v in graph.reference.upper()]
    require(
        len(obs) == header["leaves"]
        and len(ref) == header["sites"]
        and header["proof_version"] == 6,
        "v6 extent",
    )
    ns = len(ref)
    single = {
        j: len({v} | {row.get(j, v) for row in obs}) - 1 for j, v in enumerate(ref, 1)
    }
    require(sum(single.values()) == header["distinct_floor"], "base")
    _, weights, _, _, _ = rp.residue.read_receipt(proof)
    owners = defaultdict(list)
    for t in data["topology_certify_structural_site"]:
        owners[t["block"]].append(t["site"])
    require(
        len({site for block in owners.values() for site in block})
        == sum(map(len, owners.values())),
        "overlapping blocks",
    )
    surplus = {}
    reps = {}
    labels = [i + 1 for i in range(ns)]
    for i, rec in enumerate(data["topology_certify_structural_block"]):
        require(i == rec["ordinal"], "structural order")
        block = owners[i]
        first = {}
        seen = []
        for rank, record in enumerate([*obs, {}]):
            key = tuple(record.get(j, ref[j - 1]) for j in block)
            k = first.setdefault(key, rank)
            if k == rank:
                labels.append((i, rank))
            seen.append(k)
        require(len(first) == rec["distinct"], "occurrence rank")
        reps[i] = seen
        surplus[i] = rec["lower"] - sum(single[j] for j in block)
        require(surplus[i] >= 0, "bridge bound")
    byname = {label: j for j, label in enumerate(labels)}
    entries = data["topology_certify_hybrid"]
    length = header["hybrid_rows"] - header["hybrid_nodes"]
    require(
        len(entries) == header["hybrid_rows"] and 0 < length < len(entries),
        "record count",
    )
    require(all(i == row["ordinal"] for i, row in enumerate(entries)), "ordinal order")
    primitives = {}
    rows = []
    for i, t in enumerate(entries[:length]):
        kind = t["kind"]
        idx = t["index"]
        require(t["n"] == 0 and t["d"] == 1 and idx >= 0, "unexpected mass")
        aux = terms(t)
        if kind == "w":
            require(not aux, "weights")
            coefficients, rhs = weights[idx]
        elif kind == "c":
            require(not aux, "clause")
            c = data["topology_certify_structural_clause"][idx]
            coefficients, rhs = {}, Fraction(1)
            for side in ("left", "right"):
                block = c[side]
                w = Fraction(1, c[side + "_debit"])
                coefficients.update(dict.fromkeys(owners[block], w))
                rhs += w * surplus[block]
        elif kind == "b":
            require(not aux, "bridge")
            coefficients = dict.fromkeys(owners[idx], 1)
            coefficients.update({(idx, j): -1 for j in set(reps[idx])})
            rhs = surplus[idx]
        elif kind == "m":
            coefficients, rhs = rp.circuit(aux, idx, reps)
        elif kind in ("r", "t", "u", "f", "h", "p"):
            price = {
                "r": rp.projection_pair,
                "t": rp.projection_triple,
                "u": rp.projection_center,
                "f": rp.projection_fiber,
                "h": rp.projection_hidden,
                "p": rp.projection_paths,
            }[kind]
            coefficients, rhs = price(
                obs, ref, weights, data["topology_certify_weight_row"], aux, idx
            )
        elif kind == "q":
            require(
                all(v == 0 for v, j in aux[:idx])
                and len(dict(aux[idx:])) == len(aux) - idx,
                "shape",
            )
            coefficients = dict(aux[idx:])
            rhs, _ = rp.projected_price(
                obs, ref, [j for v, j in aux[:idx]], coefficients, single
            )
        else:
            require(kind == "g", "unknown recipe")
            coefficients, rhs = rp.combine(idx, aux, primitives)
        if kind != "g":
            require(i == len(primitives), "primitive after cut")
            primitives[i] = coefficients, rhs
        scale = lcm(rhs.denominator, *(c.denominator for c in coefficients.values()))
        row = {byname[k]: int(c * scale) for k, c in coefficients.items()}
        rows.append((row, int(rhs * scale)))
    return header, rows, entries[length:], len(labels)


def evaluate(h, rows, tree, columns):
    lower = h["hybrid_lower"]
    target = lower - 1
    base = h["distinct_floor"]
    cap = target - base
    require(
        cap >= 0 and max(lower, h["hybrid_prior"]) == h["lower_bound"], "claimed lower"
    )
    require(
        h["upper_bound"] - h["lower_bound"] == h["gap"]
        and h["globally_optimal"] == int(h["gap"] == 0),
        "interval",
    )
    cursor = 0
    leaves = []

    def visit(path, lo, hi):
        nonlocal cursor
        require(cursor < len(tree), "missing child")
        node = tree[cursor]
        cursor += 1
        if node["kind"] == "split":
            require(set(node) == {"ordinal", "kind", "index", "k"}, "split grammar")
            j = node["index"]
            k = node["k"]
            require(
                0 <= j < columns and lo.get(j, 0) <= k < hi.get(j, cap), "split range"
            )
            visit(path + "L", lo, {**hi, j: k})
            visit(path + "R", {**lo, j: k + 1}, hi)
            return
        require(
            node["kind"] == "leaf"
            and set(node) == {"ordinal", "kind", "d", "terms"}
            and node["d"] > 0,
            "leaf grammar",
        )
        pay = Counter()
        charge = Fraction(base)
        last = -1
        for ordinal, n in terms(node):
            require(last < ordinal < len(rows) and n > 0, "leaf selection")
            last = ordinal
            price = Fraction(n, node["d"])
            terms_i, rhs = rows[ordinal]
            charge += price * rhs
            for j, c in terms_i.items():
                pay[j] += price * c
        # The structural block inequality bounds each free occurrence
        # by a sum of site costs minus its nonnegative block excess.
        # All full, signed columns are included even when unused here.
        cost = charge
        for j in range(columns):
            residual = int(j < h["sites"]) - pay[j]
            cost += min(residual * lo.get(j, 0), residual * hi.get(j, cap))
        require(last >= 0 and cost > target, "failed strict bound")
        leaves.append(
            {
                "route": path,
                "terms": len(terms(node)),
                "charge": str(charge),
                "bound": str(cost),
            }
        )

    visit("", {}, {})
    require(cursor == len(tree), "unused trailing node")
    return leaves


def audit(source, proof):
    if not __debug__:
        raise RuntimeError("Enable primitive checker assertions")
    h, rows, tree, n = reconstruct(source, proof)
    leaves = evaluate(h, rows, tree, n)
    return {
        "lower": h["lower_bound"],
        "upper": h["upper_bound"],
        "source": sha(source.read_bytes()),
        "proof": sha(proof.read_bytes()),
        "columns": n,
        "rows": len(rows),
        "nodes": len(tree),
        "leaves": leaves,
    }


def replay(folder, binary, mutation=None):
    raw = (folder / "proof.txt").read_bytes()
    if mutation:
        old, new = mutation
        require(raw.count(old) == 1, "mutation anchor")
        raw = raw.replace(old, new)
    with TemporaryDirectory() as name:
        w = Path(name)
        (w / "source.pb").write_bytes((folder / "source.pb").read_bytes())
        (w / "proof.txt").write_bytes(raw)
        (w / "verify.l3").write_text(history.SCRIPT)
        p = subprocess.run(
            [binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
            cwd=w,
            check=False,
            text=True,
            capture_output=True,
            timeout=360,
        )
    print(p.stdout.strip(), p.stderr, flush=True)
    parsed = history.parse(p.stdout, "topology_verify")
    if mutation:
        require(
            parsed["accepted"] == "0" and parsed["status"] == "invalid",
            "accepted mutation",
        )
    else:
        require(
            p.returncode == 0
            and parsed["accepted"] == "1"
            and parsed["status"] == "verified",
            "verification",
        )
    return {"receipt": parsed, "binary": sha(binary.read_bytes()), "proof": sha(raw)}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--mutations", action="store_true")
    args = cli.parse_args()
    folder = args.folder
    result = audit(folder / "source.pb", folder / "proof.txt")
    print(result, flush=True)
    (folder / "audit.json").write_bytes(encode(result))
    if args.binary:
        native = replay(folder, args.binary)
        require(int(native["receipt"]["lower_bound"]) == result["lower"], "lower")
        (folder / "replay.json").write_bytes(encode(native))
        if args.mutations:
            cases = [
                (b"kind=split index=327 k=0", b"kind=split index=327 k=1"),
                (b"hybrid_nodes=11", b"hybrid_nodes=10"),
                (b"1:5683678416,", b"1:568367841,"),
            ]
            for i, case in enumerate(cases):
                (folder / f"invalid-{i}.json").write_bytes(
                    encode(replay(folder, args.binary, case))
                )
