#!/usr/bin/env python3
"""Count the split support of a pinned Source and a checked chart derivation."""

import argparse
from collections import Counter, defaultdict
from decimal import Decimal, localcontext
import csv
import hashlib
import json
from pathlib import Path
import re
import sys


REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tests/topology_certify"))
from replay import Work, native, parse_tree, sparse_score
from repl import check_identity, receipt


def pin(path):
    with path.open("rb") as handle:
        return {"path": str(path), "bytes": path.stat().st_size,
                "sha256": hashlib.file_digest(handle, "sha256").hexdigest()}


def table(directory, name, records, fields):
    with (directory / name).open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, list(fields), delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)


def census_graph(graph, observations):
    named_rank = {name: index for index, name in enumerate(sorted(observations))}
    named_universe = (1 << len(named_rank)) - 1
    children, incoming = defaultdict(lambda: defaultdict(list)), Counter()
    for parent, group, child, mutations in graph.edges:
        assert parent in graph.names and child in graph.names and parent != child
        children[parent][group].append((child, mutations))
        incoming[child] += 1
    roots = set(graph.names) - set(incoming)
    assert len(roots) == 1
    root = roots.pop()
    assert set(children[root]) == {0}

    # Check all Source routes against the same immutable name/reference basis.
    reference = tuple(1 << b"ACGT".index(value) for value in graph.reference.upper())
    absolute, ordered = {root: {}}, [root]
    for parent in ordered:
        for alternatives in children[parent].values():
            assert len({child for child, _ in alternatives}) == len(alternatives)
            for child, changes in alternatives:
                updated = dict(absolute[parent])
                for site, state in changes:
                    assert 0 < site <= len(reference)
                    if reference[site - 1] == state:
                        updated.pop(site, None)
                    else:
                        updated[site] = state
                assert child not in absolute or updated == absolute[child], child
                absolute[child] = updated
                incoming[child] -= 1
                if not incoming[child]:
                    ordered.append(child)
    assert len(ordered) == len(graph.names)

    inside, covers, groups = {}, {}, {}
    for node in reversed(ordered):
        if not children[node]:
            name = graph.names[node]
            assert tuple(sorted(absolute[node].items())) == observations[name]
            inside[node], covers[node] = 1, 1 << named_rank[name]
            continue
        extent, count, group_sizes = 0, 1, []
        assert sorted(children[node]) == list(range(len(children[node])))
        for alternatives in children[node].values():
            group_cover = covers[alternatives[0][0]]
            assert all(covers[child] == group_cover for child, _ in alternatives)
            assert not extent & group_cover
            size = sum(inside[child] for child, _ in alternatives)
            count *= size
            extent |= group_cover
            group_sizes.append(size)
        inside[node], covers[node], groups[node] = count, extent, group_sizes
    assert covers[root] == named_universe

    # Outside is the number of contexts for one occurrence. A clade occurs
    # once via a strict parent cover even where a parse contains unary nodes.
    outside, support = Counter({root: 1}), Counter()
    for parent in ordered:
        for alternatives, group_count in zip(children[parent].values(), groups.get(parent, ()), strict=True):
            branch_contexts = outside[parent] * (inside[parent] // group_count)
            for child, _ in alternatives:
                outside[child] += branch_contexts
                side = covers[child]
                if side != covers[parent] and 2 <= side.bit_count() < len(named_rank):
                    support[side] += branch_contexts * inside[child]
    assert all(0 < count <= inside[root] for count in support.values())
    return inside[root], support, covers, named_rank


def selected_splits(children, covers, leaves):
    splits = set()
    for parent, selected in children.items():
        for child in selected:
            side = covers[child]
            if side != covers[parent] and 2 <= side.bit_count() < leaves:
                assert side not in splits, "a clade occurred twice in the chosen derivation"
                splits.add(side)
    return splits


def binary_groups(observations, reference, named_rank):
    original = defaultdict(lambda: defaultdict(int))
    for name, row in observations.items():
        bit = 1 << named_rank[name]
        for site, state in row:
            assert state != 1 << b"ACGT".index(reference[site - 1])
            original[site][state] |= bit
    groups, trivial = defaultdict(list), 0
    for site, colors in sorted(original.items()):
        # The UA is an extra observed reference state. Each state in the
        # sparse mapping is nonreference, so precisely one makes a split.
        if len(colors) == 1:
            side = next(iter(colors.values()))
            if 2 <= side.bit_count() < len(named_rank):
                groups[side].append(site)
            else:
                trivial += 1
    return groups, trivial


def analysis_class(count, all_count, chosen):
    if not count:
        return "absent_from_source"
    if count == all_count:
        assert chosen
        return "in_every_source_parse"
    return "in_selected_parse" if chosen else "source_alternative_only"


def incompatible(left, right):
    # Sides are oriented away from the UA, which supplies the fourth
    # intersection. Remaining intersections are over named terminals.
    return bool(left & right and left & ~right and right & ~left)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("script", type=Path)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("evidence_dir", type=Path)
    args = parser.parse_args()
    script = args.script.resolve()
    stdout = args.receipt.resolve()
    evidence = args.evidence_dir.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    (source_name,) = re.search(r'load\(S,"([^"]+)"\);', script.read_text()).groups()
    source = Path(source_name)
    header, rows = receipt(stdout.read_text())
    assert header["incumbent"] == "source" and header["source_total_available"] and header["chart_exact"]
    graph = native(source)
    chosen = parse_tree(graph, rows["topology_certify_choice"], header["source_sha256"])
    observations, children, _, _, _ = chosen
    check_identity(header, observations, graph.reference, graph.reference_id)
    actual = sparse_score(graph, chosen, Work(100_000_000))
    assert actual == (header["source_total"], header["source_actual_ua"])
    total, support, covers, named_rank = census_graph(graph, observations)
    selected = selected_splits(children, covers, len(observations))
    assert selected <= support.keys()
    groups, trivial = binary_groups(observations, graph.reference.upper(), named_rank)
    keys = set(support) | groups.keys()
    universal = [side for side in support if support[side] == total]
    records = []
    with localcontext() as context:
        context.prec = 12
        for side in sorted(keys, key=lambda val: (-len(groups.get(val, ())), -support[val], val)):
            sites = groups.get(side, ())
            count = support[side]
            chosen = side in selected
            disposition = analysis_class(count, total, chosen)
            selected_crossing = sum(incompatible(side, other) for other in selected)
            universal_crossing = sum(incompatible(side, other) for other in universal)
            binary_crossings = [len(columns) for other, columns in groups.items() if incompatible(side, other)]
            records.append({"class": disposition, "site": sites[0] if sites else 0,
                            "weight": len(sites), "taxa": side.bit_count(), "selected": int(chosen),
                            "source_count": count, "source_total": total,
                            "source_fraction": str(Decimal(count) / Decimal(total)),
                            "clade_mask": hex(side), "original_columns": ",".join(map(str, sites)),
                            "selected_crossing_splits": selected_crossing,
                            "universal_crossing_splits": universal_crossing,
                            "binary_crossing_groups": len(binary_crossings),
                            "binary_crossing_columns": sum(binary_crossings)})
    fields = ("class", "site", "weight", "taxa", "selected", "source_count", "source_total",
              "source_fraction", "clade_mask", "original_columns", "selected_crossing_splits",
              "universal_crossing_splits", "binary_crossing_groups", "binary_crossing_columns")
    table(evidence, "all-splits.tsv", records, fields)
    table(evidence, "source-splits.tsv", [row for row in records if row["source_count"]], fields)
    table(evidence, "binary-partitions.tsv", [row for row in records if row["site"]], fields)
    classes = {}
    for label in sorted({row["class"] for row in records}):
        found = [row for row in records if row["class"] == label]
        overlap = [row for row in found if row["site"]]
        classes[label] = {"union_split_keys": len(found), "binary_site_groups": len(overlap),
                          "binary_original_columns": sum(row["weight"] for row in overlap)}
        if overlap:
            table(evidence, f"proposals-{label}.tsv", overlap, fields)
    comparisons = [row for row in records if row["site"]]
    refinement = [row for row in comparisons if not row["selected"] and not row["selected_crossing_splits"]]
    table(evidence, "proposals-selected-refinements.tsv", refinement, fields)
    table(evidence, "proposals-site-weight.tsv", comparisons, fields)
    table(evidence, "proposals-weight-times-source-support.tsv", sorted(
        (row for row in comparisons if row["source_count"]),
        key=lambda row: (-row["weight"] * row["source_count"], -row["selected"], row["site"])), fields)
    result = {
        "source": pin(source), "source_production_pin": header["source_sha256"],
        "observation_pin": header["observations_sha256"], "reference_pin": header["reference_sha256"],
        "inputs": [pin(script), pin(stdout)], "nodes": len(graph.names), "edges": len(graph.edges),
        "source_splits": pin(evidence / "source-splits.tsv"),
        "named_leaves": len(observations), "sites": len(graph.reference),
        "selected_total_ua": list(actual), "selected_nontrivial_splits": len(selected),
        "source_derivations": total, "supported_nontrivial_splits": len(support),
        "nontrivial_binary_groups": len(groups), "trivial_binary_columns": trivial,
        "selected_compatible_binary_site_groups_without_selected_split": len(refinement),
        "selected_compatible_binary_columns_without_selected_split": sum(row["weight"] for row in refinement),
        "rank_convention": "zero-based byte-sorted sample names, masks exclude fixed UA",
        "denominator_scope": "all distinct Source derivations with equal weight, counted by edge choices",
        "class_counts": classes,
    }
    (evidence / "census.json").write_text(json.dumps(result, indent=2) + "\n")
    (evidence / "name-ranks.txt").write_bytes(b"\n".join(sorted(observations)) + b"\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
