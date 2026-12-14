"""Optional archive calibration for test_joint_condition. Needs NumPy and the trusted sibling archive."""

import argparse
import hashlib
import itertools
import json
import subprocess
import sys
from ast import literal_eval
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "docs/atg"))
import implicit_lift as reference
from paired import PAIR_IDX, PAIRS, TRIPLES, cover12, evaluate, joint_paths, pairwise


def check(ok, detail):
    if not ok:
        raise ValueError(detail)


def native(binary, path, requests):
    text = "".join(
        f"{int(len(p) <= 2)} {len(p)} {' '.join(map(str, p))}\n" for p in requests
    )
    out = subprocess.check_output(
        [binary, "--archive", path], input=text, text=True, timeout=300
    )
    costs, events = {}, {}
    total_work, peak = 0, 0
    for line in out.splitlines():
        kind, *fields = line.split()
        values = tuple(map(int, fields))
        if kind == "source":
            nodes, edges, intake, load_peak = values
        elif kind == "query":
            index, score, work, allocated, selected = values
            check(index == len(costs) and selected > 0, line)
            sites = requests[index]
            costs[sites] = score
            events[sites] = {}
            total_work += work
            peak = max(peak, allocated)
        else:
            check(kind == "action", line)
            parent, _slot, child, value, mask = values
            check(bool(mask) == (child >= 0), line)
            # Slots identify equal-cover alternatives. In these frozen DAGs
            # no physical child can occur twice under the same parent. The
            # parent bypass price is the same at each of its slots.
            key = parent, child
            if key in events[sites]:
                check(child == -1 and events[sites][key] == value, line)
            events[sites][key] = value
    check(len(costs) == len(requests), "incomplete query list")
    return (
        costs,
        events,
        {
            "nodes": nodes,
            "edges": edges,
            "load_work": intake,
            "load_peak": load_peak,
            "query_work": total_work,
            "query_peak": peak,
        },
    )


def diagnostics(deck, sites, floors, arcs, gaps, forced):
    # All native prices were checked against these rows. Evaluate them
    # jointly in the existing Python integer-cover and exact profile DPs.
    paths, _ = joint_paths(deck, arcs, forced, gaps)
    prices = evaluate(paths, gaps, TRIPLES)
    vectors, *_ = reference.exact(deck)
    exact = reference.subsets(
        tuple(a - b for a, b in zip(row, floors, strict=True)) for row in vectors
    )
    possible = recovered = 0
    misses = {}
    for triple, got in zip(TRIPLES, prices.tolist(), strict=True):
        base = reference.triple_cover(
            *(gaps[PAIR_IDX[p]] for p in itertools.combinations(triple, 2))
        )
        target = exact[sum(1 << i for i in triple)]
        check(base <= got <= target, (triple, base, got, target))
        possible += target - base
        recovered += got - base
        if got < target:
            misses[str(tuple(sites[i] for i in triple))] = (got, target)
    twelve = cover12(paths)
    check(twelve == exact[-1], ("panel mismatch", twelve, exact[-1]))
    return {
        "triple_units": possible,
        "recovered": recovered,
        "misses": misses,
        "panel_cost": twelve + sum(floors),
        "panel_gap": twelve,
    }


def compare(binary, name, kind, pin, sites):
    path = reference.checked(pin)
    singles = [(site,) for site in sites]
    pairs = [(sites[i], sites[j]) for i, j in PAIRS]
    queries = singles + pairs
    expected = {}
    if kind == "historical":
        grade = reference.read(name, "SOURCE-GRADE")
        four = grade["four_block"]
        expected[tuple(four["fixed_reference_original_columns"])] = four["coherent"][
            "value"
        ]
        six = reference.read(name, "WIDE-FACTOR-LOCK")[
            "exact_reference_original_columns"
        ]
        expected[tuple(six)] = reference.read(name, "WIDE-FACTOR-GRADE")[
            "exact_fixed_block_value"
        ]
        queries += list(expected)
    if name == "d4-early" and kind == "label":
        queries.extend([(1762, 1484, 1390), (1764, 1484, 1390)])
    costs, events, metrics = native(binary, path, queries)
    for pos, value in expected.items():
        check(costs[pos] == value, (name, pos, value, costs[pos]))

    # Compare every physical choice with separate Python tables rebuilt
    # directly from the archived protobuf, including all 66 coherent pairs.
    deck = reference.Deck(path, sites)
    floors, groups, arcs, _ = reference.marginal(deck)
    gaps, conditioned = pairwise(deck, floors)
    labels = deck.wire_labels
    for (v, j, c), row in arcs.items():
        key = labels[v], labels[c]
        for i, pos in enumerate(singles):
            check(events[pos][key] == floors[i] + row[i], (name, pos, key))
        for pos, gap in zip(pairs, conditioned[v, j, c], strict=True):
            check(
                events[pos][key] == sum(costs[s,] for s in pos) + gap,
                (name, pos, key),
            )
    for (v, j), rows in groups.items():
        for i, pos in enumerate(singles):
            value = (
                floors[i] + rows[-1][i]
                if len(rows) > len(deck.groups[v][j])
                else (1 << 64) - 1
            )
            check(events[pos][labels[v], -1] == value, (name, pos, v))
    check(tuple(costs[pos] for pos in singles) == floors, (name, floors))
    for pos, gap in zip(pairs, gaps, strict=True):
        check(costs[pos] == sum(costs[s,] for s in pos) + gap, (name, pos, gap))

    if name != "hamming":
        metrics.update(diagnostics(deck, sites, floors, arcs, gaps, conditioned))
        if metrics["misses"]:
            check(name == "d4-early" and kind == "label", metrics["misses"])
            for p, (_, target) in metrics["misses"].items():
                pos = literal_eval(p)
                ordered = next(query for query in queries if set(query) == set(pos))
                check(
                    costs[ordered] == target + sum(costs[s,] for s in pos),
                    (pos, target),
                )
    cards = 0
    if kind == "historical":
        prior = reference.read(name, "SOURCE-PAIR-LOCK")
        check(list(floors) == prior["singleton_cost"], (name, "archived singletons"))
        for pos, value in grade["scores"].items():
            pair = literal_eval(pos)
            key = pair if pair in costs else pair[::-1]
            check(costs[key] == value["full"]["value"], (name, pos, value))
        for pos, value in reference.read(name, "MARGINAL-GRADE")["data"].items():
            pair = literal_eval(pos)
            for record in value["physical_proof_rows"]:
                parent = record["wire_parent"]
                deltas = [
                    sum(events[s,][parent, c] - costs[s,] for s in pair)
                    for c in record["physical_child_wire_ids"]
                ]
                check(deltas == record["conditional_prod_gaps"], (parent, pos))
                bypass = [min(10**12, events[s,][parent, -1]) - costs[s,] for s in pair]
                check(bypass == record["exact_absent_site_penalties"], (parent, pos))
                cards += 1
    print(
        json.dumps(
            dict(
                owner=name,
                selection=kind,
                source_sha256=pin["sha256"],
                cards=cards,
                sites=list(sites),
                slots=len(groups),
                singleton_minima=list(floors),
                singleton_actions=len(arcs) * len(singles),
                pair_actions=len(arcs) * len(pairs),
                pair_minima=len(pairs),
                blocks={str(pos): costs[pos] for pos in expected},
                **metrics,
            )
        ),
        flush=True,
    )
    return cards


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--hamming", action="store_true")
    parser.add_argument(
        "--owner", choices=("d4-early", "d4-late", "startmat-early", "startmat-late")
    )
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    print(
        json.dumps({"binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest()}),
        flush=True,
    )
    frames = json.loads((reference.C / "SOURCE-LOCK.json").read_text())["frames"]
    cards = 0
    for name, frame in frames.items():
        if args.owner and args.owner != name:
            continue
        for kind in ("historical", "witness", "label"):
            if name == "startmat-early" and kind == "label":
                continue  # Fewer than twelve positions vary across slot labels.
            sites = reference.select(frame, kind)
            cards += compare(binary, name, kind, frame["source"], sites)
    if not args.owner:
        check(cards == 168, cards)
    if args.hamming:
        folder = (
            reference.BASE
            / "startmat-hamming-one.js9vnYuf"
            / "historical-best-graft-source-union"
        )
        pin = json.loads((folder / "FINAL.json").read_text())["source"]
        compare(
            binary,
            "hamming",
            "transfer",
            pin,
            frames["startmat-late"]["selected_original_sites"],
        )


if __name__ == "__main__":
    main()
