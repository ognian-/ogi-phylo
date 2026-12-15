"""Audit the sealed partial-trace nominations and the exact opening frontier."""

import argparse
import json
from collections import Counter
from itertools import combinations
from math import comb
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Chart, Menu, digest, dump, load
from d1_frontier import subsets
from paired_clades import Union


def value(scores, enabled):
    return min(scores.get(t, float("inf")) for t in subsets(tuple(sorted(enabled))))


def effects(scores, n, k):
    """Count all menus. Adding inactive coordinates has zero mixed effect."""
    relevant = sorted(set().union(*scores))
    base = scores[()]
    report = []
    for size in range(1, k + 1):
        gains = Counter()
        mixed = Counter()
        minimal = []
        for r in range(size + 1):
            copies = comb(n - len(relevant), size - r)
            for s in combinations(relevant, r):
                gain = base - value(scores, s)
                gains[gain] += copies
                if r < size:
                    mixed[0] += copies
                else:
                    delta = sum(
                        (-1) ** (size - len(t)) * (base - value(scores, t))
                        for t in subsets(s)
                    )
                    mixed[delta] += 1
                    if gain and all(
                        value(scores, t) == base for t in subsets(s) if t != s
                    ):
                        minimal.append(s)
        assert sum(gains.values()) == sum(mixed.values()) == comb(n, size)
        report.append(
            {"size": size, "gains": gains, "mixed": mixed, "flat_proper": minimal}
        )
    return report


def grade_rankings(scores, effect, nominations):
    winners = set(effect[2]["flat_proper"])
    base = scores[()]
    order = {}
    for method, ranking in nominations["orders"].items():
        rows = []
        for b in nominations["budgets"]:
            prefix = set(ranking[:b])
            visible = [s for s in scores if len(s) <= 3 and prefix.issuperset(s)]
            rows.append(
                {
                    "opened": b,
                    "best_through_three": base - min(scores[s] for s in visible),
                    "strict_supports": [
                        sum(len(s) == k for s in visible) for k in (1, 2, 3)
                    ],
                    "flat_proper": len(winners.intersection(visible)),
                }
            )
        order[method] = rows
    triples = {}
    for method, ranking in nominations["triples"].items():
        rows = []
        for b in nominations["quotas"]:
            prefix = [tuple(v) for v in ranking[:b]]
            assert len(prefix) == len(set(prefix))
            rows.append(
                {
                    "quotes": b,
                    "improving": sum(value(scores, t) < base for t in prefix),
                    "strict_supports": sum(t in scores for t in prefix),
                    "flat_proper": len(winners.intersection(prefix)),
                }
            )
        triples[method] = rows
    seen = set(nominations["seen_contacts"])
    coverage = Counter(len(seen.intersection(s)) for s in winners)
    return {"ranks": order, "triples": triples, "pilot_flat_coverage": coverage}


def historical(menu):
    # The archived subset winner first becomes available in this grader.
    from paired_contacts import TARGET, detect

    assert (
        digest(TARGET)
        == "aaeeabb0f637f92eb794707976c5d524e2b59ccff74d406a1be8e4caa38a7317"
    )
    target = Union()
    target.add(TARGET)
    ids = [
        menu.contact.index((menu.canon[p], j, menu.canon[c]))
        for p, j, c in detect(menu.u, target)
    ]
    assert len(set(ids)) == 4
    return ids


def price_subsets(menu, ids, scores):
    """Reoptimize every subset of an enabled menu on the same initial grammar."""
    full = set(range(len(menu.contact)))
    chart = Chart(menu, range(len(menu.ref)), full - set(ids))
    old = chart.counters()
    rows = {}

    def visit():
        enabled = tuple(sorted(c for c in ids if c not in chart.blocked))
        if enabled in rows:
            return
        cost, trace = chart.minimum()
        assert set(trace[1]) <= set(enabled)
        if len(enabled) <= 3:
            assert value(scores, enabled) == cost
        rows[enabled] = cost
        for c in enabled:
            child = tuple(v for v in enabled if v != c)
            if child not in rows:
                chart.with_deleted(c, visit)

    visit()
    assert len(rows) == 2 ** len(ids)
    return rows, {"full": old, "all": chart.counters()}


def emit(menu, trace, path):
    chosen = {}
    roots = [trace]
    for v, _, children in roots:
        assert v not in chosen
        chosen[v] = [child[0] for child in children]
        roots.extend(children)
    assert set(chosen) & set(menu.u.leaves) == set(menu.u.leaves)
    menu.u.write(path, trace[0], chosen)


def check_witness(menu, trace, path):
    """Recheck the assigned tree against the donors and the actual offered parse."""
    assigned = Union()
    assigned.add(path)
    original = menu.u
    assert assigned.identity == original.identity
    assert {name: assigned.states[v] for v, name in assigned.leaves.items()} == {
        name: original.states[v] for v, name in original.leaves.items()
    }
    # On a literal tree, the named partitions uniquely identify the structure.
    # Ignore the free states chosen by assignment at internal nodes.
    todo = [trace]
    for _, _, children in todo:
        todo.extend(children)
    expected = {original.partitions[v] for v, _, children in todo if children}
    actual = {assigned.partitions[v] for v in assigned.groups}
    assert len(assigned.roots) == 1
    assert all(len(slot) == 1 for slots in assigned.groups.values() for slot in slots)
    assert len(actual) == len(assigned.groups) and expected == actual
    print(
        "checked",
        len(assigned.leaves),
        "named sequences and",
        len(actual),
        "partitions",
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("owner", type=Path)
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--cpu", type=int, default=10)
    args = parser.parse_args()
    pilots = args.owner / "pilot"
    path = pilots / "nominations.json"
    nominations = json.loads(path.read_text())
    sealed = pilots / "sealed.json"
    assert digest(sealed) == nominations["pilots_sha256"]
    source = json.loads(sealed.read_text())
    assert tuple(source["inputs"]) == DIGESTS
    catalog = pilots / "catalog.json"
    assert digest(catalog) == source["catalog_sha256"]
    receipt = json.loads((args.owner / "frontier-3.json").read_text())
    assert receipt["seal"] == digest(path) and receipt["k"] == 3
    scores = {tuple(row["used"]): row["score"] for row in receipt["rows"]}
    assert len(scores) == len(receipt["rows"])
    menu = Menu(load())
    assert list(menu.catalog()) == [
        (i, p, j, c, n, k, tuple(a), tuple(b))
        for i, p, j, c, n, k, a, b in json.loads(catalog.read_text())
    ]
    paid = range(len(menu.ref))
    effect = effects(scores, len(menu.contact), 3)
    print(
        "counts",
        [(r["size"], r["gains"], len(r["flat_proper"])) for r in effect],
        flush=True,
    )
    stats = grade_rankings(scores, effect, nominations)
    started = process_time()
    chart = Chart(menu, paid)
    value_all, winner = chart.minimum()
    full_time = process_time() - started
    print("full closure", value_all, winner[1], chart.counters(), flush=True)
    ids = historical(menu)
    started = process_time()
    direct, work = price_subsets(menu, ids, scores)
    historical_time = process_time() - started
    mask_rows = []
    for mask in range(16):
        enabled = tuple(sorted(c for i, c in enumerate(ids) if mask & (1 << i)))
        gain = direct[()] - direct[enabled]
        assert gain == (mask.bit_count() if mask & 4 else int(mask == 11))
        mixed = sum(
            (direct[()] - direct[t]) * (-1) ** (len(enabled) - len(t))
            for t in subsets(enabled)
        )
        mask_rows.append({"mask": mask, "gain": gain, "mixed": mixed})
    assert value_all == direct[tuple(sorted(ids))]
    print("historical", ids, "minimum", value_all, "base", direct[()], flush=True)
    result = {
        "effects": effect,
        "rankings": stats,
        "historical": ids,
        "historical_grades": mask_rows,
        "historical_work": work,
        "historical_cpu": historical_time,
        "full": chart.counters(),
        "full_cpu": full_time,
        "expanded": value_all,
        "witness": winner[1],
        "distinct_active": len(set().union(*scores)),
        "feasible_physical_aliases": sum(
            len(a) * len(b) for *_, a, b in menu.catalog()
        ),
        "catalog_sha256": digest(catalog),
        "nominations_sha256": digest(path),
    }
    dump(args.owner / "grade.json", result)
    if args.verify:
        from tools.larch3_shared.adaptive_pairs import verify_tree

        out = args.owner / "verification"
        out.mkdir()
        # Literal closure optimum and a separately constrained flat-pair winner.
        triple = tuple(sorted(ids[i] for i in (0, 1, 3)))
        restricted = Chart(menu, paid, set(range(len(menu.contact))) - set(triple))
        minimal, second = restricted.minimum()
        assert second[1] == triple and minimal == scores[triple]
        for name, cost, t in (
            ("expanded", value_all, winner),
            ("triple", minimal, second),
        ):
            literal = out / (name + ".pb")
            emit(menu, t, literal)
            check = verify_tree(
                args.verify.resolve(strict=True),
                literal,
                out / name,
                cpus=[args.cpu],
                seconds=240,
                memory_bytes=6 << 30,
            )
            assert check["status"] == "complete" and check["score"]["TOTAL"] == cost
            check_witness(menu, t, out / name / "witness.pb")
            print("native", name, check["score"], flush=True)


if __name__ == "__main__":
    main()
