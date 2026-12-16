"""Find and independently check all-moduli ceilings on the three fixed long recipes."""

import argparse
import json
from math import ceil, lcm, prod
from pathlib import Path
from unittest.mock import patch

import adapt_pack
import geo_residue_witness as signed
import hybrid
import next_records
import response_proof
from flow_records import read, require


def equations(root, spec):
    """Reuse the proof audit, retaining its exact integer equation system."""
    folder = root / spec["lower_owner"]
    source, receipt = folder / "source.pb", folder / "proof.txt"
    read(source, spec["lower_source_file_sha256"])
    read(receipt, spec["lower_proof_sha256"])
    exact = hybrid.exact
    systems = []
    primitives = {}
    combine = response_proof.combine

    def capture(base, selected):
        result = exact(base, selected)
        rows = {k: (a, b) for k, (a, b, _) in selected.items()}
        systems.append((result, base, rows))
        return result

    def ingredients(divisor, terms, bank):
        # The zero-mass support is visible only to the cut reconstruction.
        primitives.update(bank)
        return combine(divisor, terms, bank)

    with (
        patch.object(hybrid, "exact", capture),
        patch.object(response_proof, "combine", ingredients),
    ):
        checked = response_proof.audit(source, receipt)
    require(checked["lower"] == int(spec["lower"]), "prior lower mismatch")
    (((total, prices, slacks, columns, rhs), base, rows),) = systems
    rows.update(primitives)
    require(set(rows) == set(range(checked["rows"])), "incomplete ingredient bank")
    cells = slacks + [(v, prices[k]) for k, v in columns.items()]
    bonuses = {
        str(p): hybrid.mod_extra(prices, slacks, columns, rhs, p, cap=65536)[0]
        for p in (2, 3, 5)
    }
    return total, cells, rhs, bonuses, base, rows


def meet(mod, target, paid, budget, stats):
    """Try up to three paid moves from either side. A miss remains unresolved."""
    scale = lcm(budget.denominator, *(w.denominator for _, w in paid))
    limit = int(budget * scale)
    choices = sorted(
        (int(w * scale), i, v) for i, (v, w) in enumerate(paid) if w <= budget
    )
    stats["affordable"] = len(choices)
    seen = {(0, (0,) * len(mod)): ()}
    for depth in (1, 2, 3):
        layer = {}
        for (cost, point), prefix in seen.items():
            if len(prefix) != depth - 1:
                continue
            for weight, i, move in choices:
                if cost + weight > limit:
                    break
                if prefix and i < prefix[-1]:
                    continue
                x = tuple((v + d) % m for v, d, m in zip(point, move, mod, strict=True))
                y = tuple((b - v) % m for b, v, m in zip(target, x, mod, strict=True))
                other = limit - cost - weight, y
                if other in seen or other in layer:
                    stats["keys"] = len(seen) + len(layer)
                    return (
                        prefix + (i,) + (seen[other] if other in seen else layer[other])
                    )
                key = cost + weight, x
                if key not in seen:
                    layer.setdefault(key, prefix + (i,))
        seen.update(layer)
    raise RuntimeError("no short witness found")


def recover(cells, rhs, budget):
    stats = {}
    shortest = signed.shortest

    def choose(mod, target, paid, recipe):
        stats.update(group=list(mod), moves=len(paid))
        if prod(mod) * len(paid) <= 1_000_000:
            cost, arcs = shortest(mod, target, paid, recipe)
            stats.update(method="shortest", arcs=arcs)
        else:
            recipe.extend(meet(mod, target, paid, budget, stats))
            cost = sum(paid[i][1] for i in recipe)
            stats.update(method="meet")
        stats["length"] = len(recipe)
        return cost, stats.get("arcs", 0)

    # Replace only the projected path search. The existing integer
    # elimination recovers free variables in the original coordinates.
    with patch.object(signed, "shortest", choose):
        record = signed.recover(cells, rhs)
    require(record is not None, "unresolved integer lift")
    return {"witness": record, "search": stats}


def run(args, spec):
    name = spec["case"]
    total, cells, rhs, bonuses, base, rows = equations(args.archive, spec)
    endpoint = ceil(total + max(bonuses.values()))
    header = {
        "case": name,
        "receipt": spec["lower_proof_sha256"],
        "total": str(total),
        "charges": {k: str(v) for k, v in bonuses.items()},
        "ceiling": endpoint,
        "equations": len(rhs),
        "columns": len(cells),
        "receipt_rows": len(rows),
    }
    path = args.out / (name + ".json")
    if args.check:
        result = json.loads(path.read_bytes())
        require(
            all(result[k] == v for k, v in header.items()),
            "witness source or value mismatch",
        )
    else:
        result = {**header, **recover(cells, rhs, endpoint - total)}
        _, point = adapt_pack.integer(rows, base, args.seconds)
        result["point"] = list(point.items())
    # Independent stronger test. The candidate must satisfy even the
    # zero-mass primitives. It may still be unrealizable by a tree.
    point = {k if type(k) is int else tuple(k): v for k, v in result["point"]}
    require(len(point) == len(result["point"]), "repeated coordinate")
    domain = {k for a, _ in rows.values() for k in a}
    require(
        point.keys() <= domain
        and all(
            type(k) is int
            or (type(k) is tuple and len(k) == 2 and all(type(i) is int for i in k))
            for k in point
        ),
        "invalid site or occurrence coordinate",
    )
    require(
        adapt_pack.prove_point(rows, base, point) == endpoint,
        "integer point missed target",
    )
    # This identity check needs no projected states, factorization or
    # shortest-path calculation. Free coefficients alone may be negative.
    record = result["witness"]
    charge = signed.verify(cells, rhs, record)
    require(total + charge == endpoint, "integer ceiling remains open")
    if not args.check:
        path.write_text(json.dumps(result, indent=2) + "\n")
    print(name, total, header["charges"], charge, endpoint, flush=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument(
        "--seconds",
        type=int,
        default=60,
        help="MILP search seconds per recipe, ignored for --check",
    )
    cli.add_argument("--archive", type=Path, default=hybrid.ARCHIVE)
    cli.add_argument(
        "--check",
        action="store_true",
        help="Verify existing signed vectors without Smith reduction",
    )
    args = cli.parse_args()
    if not args.check:
        args.out.mkdir(parents=True)
    for spec in next_records.inputs(args.archive):
        if spec["case"] in {"d1", "d3", "d4"}:
            run(args, spec)


if __name__ == "__main__":
    main()
