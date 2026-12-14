"""Index distant apertures by pairs of local Fitch costs on one original.

This research script emits quotes for optimizer-combine.py. A strict quote alone
does not certify a better full tree or entitle it to admission into a Source.
"""

import argparse
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path
from time import monotonic

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.larch3_shared import adaptive_pairs as paid
from tools.larch3_shared import repair, worker


def marks(tree, profiles, node):
    """Sites paying at least one unit in this node's free inside fold."""
    kids = tree.children[node]
    masks = [profiles.inside[k][1] for k in kids]
    for site, _ in paid.active(masks, tree.reference, tree.meter):
        yield site


def apertures(tree, profiles, width, minimum, limit):
    """Join paying endpoints through a common ancestor, including exterior losses."""
    meter = tree.meter
    index = defaultdict(list)
    result = defaultdict(set)
    for endpoint in tree.order:
        if not 2 <= len(tree.children[endpoint]) <= width or endpoint == tree.ua:
            continue
        sites = tuple(marks(tree, profiles, endpoint))
        if not sites:
            continue
        host = endpoint
        path = ()
        columns = len(tree.children[endpoint])
        while host != tree.ua and len(path) <= limit and columns <= width:
            meter.add("path_ends", len(sites))
            for site in sites:
                # The exterior is one unary observation on the proposed root.
                default = tree.reference[site]
                if len(path) >= minimum and not (
                    profiles.inside[host][1].get(site, default)
                    & profiles.exterior(host).get(site, default)
                ):
                    result[host, path].add(site)
                for other, count in index[host, site]:
                    meter.add("path_joins")
                    if path and other and path[0] == other[0]:
                        continue
                    if (
                        minimum <= len(path) + len(other) <= limit
                        and columns + count <= width
                    ):
                        result[host, other + path].add(site)
                index[host, site].append((path, columns - len(tree.children[host])))
            path = (host,) + path
            host = tree.parent[host]
            columns += len(tree.children[host]) - 1
    return result


def search(tree, args, result):
    meter = tree.meter
    profiles = paid.Profiles(tree)
    policy = repair.RepairPolicy(
        work_limit=args.work, loss_rows=args.loss_rows, archive_limit=4096
    )
    budget = repair.Budget(meter, policy)
    paths = apertures(tree, profiles, args.width, args.minimum, args.limit)
    print("path lengths", Counter(len(k[1]) for k in paths), flush=True)
    level = {
        "strict": 0,
        "inspected": 0,
        "nominated": len(paths),
        "seed_rows": 0,
        "repair_prices": 0,
        "repair_duplicates": 0,
        "repair_strict": 0,
        "repair_open": 0,
        "repair_wins": [],
        "eligible": 0,
    }
    result["depths"].append(level)
    for (host, edges), sites in sorted(paths.items(), key=lambda p: len(p[0][1])):
        level["inspected"] += 1
        atoms, old = paid.parts(tree.children, host, edges)
        outer = profiles.exterior(host)
        for site in sites:
            meter.add("path_intervals", len(atoms))
            masks = tuple(
                profiles.inside[k][1].get(site, tree.reference[site]) for k in atoms
            )
            outside = outer.get(site, tree.reference[site])
            if any(
                hit & outside and all(m & hit for m in masks)
                for hit in paid.HITTING_SETS
                if hit.bit_count() == 2
            ):
                break
        else:
            continue
        level["seed_rows"] += 1
        space = paid.prepare(tree, profiles, host, edges, args.debit)
        if space is None:
            continue
        _, rows, debit = space
        level["eligible"] += 1
        if not any(site in sites and price >= 2 for site, _, _, price, _, _ in rows):
            raise ValueError("two local costs missing on nominated opening")
        seen = set()
        try:
            for stage, originals, shape in repair.proposals(old, rows, budget):
                budget.add("repair_layout_keys", len(atoms))
                if shape in seen:
                    level["repair_duplicates"] += 1
                    continue
                seen.add(shape)
                changes = paid.quote_layout(
                    shape, rows, len(atoms), budget, "repair_original_prices"
                )
                level["repair_prices"] += 1
                delta = sum(changes.values())
                if delta < 0:
                    offer = {
                        "carrier": host,
                        "released": edges,
                        "shape": paid.wire_shape(shape, atoms),
                        "pair": None,
                        "method": "repair_" + stage,
                        "selected_originals": originals,
                        "delta": delta,
                        "original_deltas": changes,
                        "debit": debit,
                        "active_originals": len(rows),
                    }
                    level["repair_strict"] += 1
                    if len(level["repair_wins"]) < policy.archive_limit:
                        level["repair_wins"].append(offer)
                        print(
                            "strict", host, edges, debit, originals, changes, flush=True
                        )
        except repair.Cap as error:
            level["repair_open"] += 1
            if str(error) == "repair_work_cap":
                raise
    result.update(
        stop="interval_cap" if level["repair_open"] else "completed_indexed_paths"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tree", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--width", type=int, default=48)
    parser.add_argument("--minimum", type=int, default=3)
    parser.add_argument("--limit", type=int, default=6)
    parser.add_argument("--debit", type=int, default=40)
    parser.add_argument("--loss-rows", type=int, default=3)
    parser.add_argument("--seconds", type=float, default=600)
    parser.add_argument("--work", type=int, default=500_000_000)
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    start = monotonic()
    meter = paid.Meter(args.work, start + args.seconds, 2 << 30)
    result = {
        "basis": worker.pin(args.tree),
        "depths": [],
        "policy": json.loads(json.dumps(vars(args), default=str)),
    }
    try:
        tree = paid.Tree(result["basis"], meter)
        result["input_score"] = {"TOTAL": tree.total, "actual_UA": tree.actual_ua}
        search(tree, args, result)
    except (paid.Limit, repair.Cap) as error:
        result.update(stop=str(error))
    result.update(
        work=meter.spent,
        operations=dict(meter.operations),
        elapsed_s=monotonic() - start,
    )
    worker.write(args.out / "PRODUCER.json", result)
    for level in result["depths"]:
        print({k: v for k, v in level.items() if k != "repair_wins"})
    print(result["stop"], result["work"], result["elapsed_s"])


if __name__ == "__main__":
    main()
