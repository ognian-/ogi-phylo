"""Exploratory minimization above the incoming addresses of B15.

python3 -B tests/topology_family/b15_suffix_context.py LARCH_DATA
"""

import csv
import json
import random
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from b15_suffix import address_family, b14, count, experiment, graph, guard_family, truth_table


def minimize(trace):
    """Distinguish subtree states only by their accepting *whole-tree* contexts."""
    incoming = defaultdict(set)
    labels = defaultdict(dict)
    completed = {}
    renamed = []
    events = 0
    for pid in reversed(range(len(trace))):
        span, parts, moves, ends = trace[pid]
        # All parents of this clade have already been processed. Its
        # different root partitions may use one common alphabet of states.
        following = {}
        for owner, gate in ends.items():
            signature = frozenset(incoming[span, gate])
            assert signature or not span
            alphabet = labels[span]
            label = alphabet.setdefault(signature, len(alphabet))
            following[owner] = completed[span, gate] = label
        compact = []
        for k in reversed(range(len(parts))):
            prefixes = defaultdict(set)
            for prev, child, dest in moves[k]:
                events += 1
                # The public slot address, raw left prefix and right
                # continuation determine acceptance of this child.
                incoming[parts[k], child].add((pid, k, prev, following[dest]))
                prefixes[prev].add((child, following[dest]))
            alphabet = {}
            prior = {prev: alphabet.setdefault(frozenset(row), len(alphabet))
                     for prev, row in prefixes.items()}
            compact.append((prior, following))
            following = prior
        assert len(following) == 1
        renamed.append(list(reversed(compact)))
    assert len(labels[0]) == 1
    return completed, list(reversed(renamed)), events


def replay(trace, completed, renamed):
    """Check all quotient transitions, including rejection, and reconstruct support."""
    counts = Counter((span, label) for (span, _), label in completed.items())
    circuit = experiment.Circuit()
    inside = {}
    transitions = width = direct_width = partition_states = 0
    for (span, parts, moves, ends), layers in zip(trace, renamed, strict=True):
        current = {0: None}
        for child_span, rules, (prior, following) in zip(parts, moves, layers, strict=True):
            raw = Counter(prior.values())
            merged = {}
            active = Counter()
            for prev, child, dest in rules:
                address = prior[prev], completed[child_span, child]
                active[address] += 1
                assert merged.setdefault(address, following[dest]) == following[dest]
            columns = defaultdict(set)
            for (p, x), q in merged.items():
                # A nonempty rectangle must accept every pair of its members.
                assert active[p, x] == raw[p] * counts[child_span, x]
                columns[x].add((p, q))
            # Share a child sum whenever all left prefixes give the same
            # transition. The complete child labels may still differ at
            # other incoming slots.
            groups = {}
            for x, destinations in columns.items():
                signature = frozenset(destinations)
                groups[signature] = circuit.accumulate(groups.get(signature), inside[child_span, x])
            out = {}
            for signature, term in groups.items():
                for p, q in signature:
                    product = circuit.accumulate(current[p], term, True)
                    out[q] = circuit.accumulate(out.get(q), product)
            transitions += len(merged)
            current = out
            width = max(width, len(out))
            direct_width = max(direct_width, len(following))
        if not parts:
            current = {0: 0}
        if span:
            partition_states += len(current)
        for q, gate in current.items():
            inside[span, q] = circuit.accumulate(inside.get((span, q)), gate)
    full = max(span for span, _ in inside)
    circuit.mark = [(span, gate) for (span, _), gate in inside.items()
                    if span != full and span.bit_count() > 1]
    multiplicities = Counter(span for span, _ in inside if span)
    return (circuit.evaluate(inside[0, 0]), partition_states, len(inside) - 1, len(circuit.ops),
            direct_width, width, transitions, len(multiplicities),
            sum(k > 1 for k in multiplicities.values()), max(multiplicities.values()))


def panels(data):
    for n, identify in ((8, False), (8, True)):
        yield "prefix-8-identified" if identify else "prefix-8", b14.prefix(n, identify)
    for state in (False, True):
        yield "edited" if state else "address", graph(*address_family(state))
    yield "guard-8", graph(*guard_family(8)[:2])
    for case, (file, digest, mode) in experiment.CASES.items():
        yield case, experiment.read(data / file, digest, mode)[0]


def controls():
    rng = random.Random(20261222)
    for _ in range(64):
        n = rng.randint(2, 4)
        tips, nodes = count.boxes([[rng.sample(range(5), rng.randint(1, 4)) for _ in range(n)]
                                  for _ in range(rng.randint(3, 7))])
        trace = []
        original, _ = truth_table(graph(tips, nodes), trace)
        classes, renamed, _ = minimize(trace)
        actual = replay(trace, classes, renamed)[0]
        trees, _, rows = count.explicit(tips, nodes)
        assert actual == original == (trees, {m: x for m, (x, _) in rows.items()})


def main(data):
    controls()
    pins = json.loads((count.ORACLES / "counts.json").read_bytes())
    table = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    table.writerow(["case", "clades", "states", "partition_states", "new_states", "gates", "new_gates",
                    "prefix", "new_prefix", "transitions", "new_transitions", "support_rows",
                    "split_clades", "max_states_per_clade"])
    for name, g in panels(data):
        trace = []
        expected, stats = truth_table(g, trace)
        labels, renamed, size = minimize(trace)
        actual, separate, states, gates, before, after, reduced, clades, split, peak = replay(trace, labels, renamed)
        assert expected == actual
        assert stats["max_prefix"] == before
        if name in pins:
            assert actual[0] == pins[name]["distinct_topologies"]
            _, raw = experiment.routes(g)
            _, folded = experiment.routes(experiment.fold(g))
            rows = "".join(f"{m:x}\t{actual[1][m]}\t{raw[m]}\t{folded[m]}\n" for m in sorted(actual[1]))
            assert sha256(rows.encode()).hexdigest() == pins[name]["support_rows_sha256"]
        table.writerow([name, clades, stats["states"], separate, states, stats["gates"], gates,
                        before, after, size, reduced, len(expected[1]), split, peak])


if __name__ == "__main__":
    if len(sys.argv) != 2 or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b15_suffix_context.py LARCH_DATA")
    main(Path(sys.argv[1]))
