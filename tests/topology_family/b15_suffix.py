"""Verify exact coverage by unions of continuation products.

python3 -B tests/topology_family/b15_suffix.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import json
import random
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

import b14_suffix as b14
import count
import experiment


class Suite(count.Suite):
    def invoke(self, name, source, *args, **kwargs):
        return super().invoke(name, source, "--suffix", "--cover", *args, **kwargs)


def truth_table(g, trace=None):
    """Keep actual prefixes and compare answers to *all* available suffix probes.

    The native implementation removes redundant probes and saturates owner sets.
    Here we retain the complete probe space and one original prefix per answer.
    """
    incoming, partitions = defaultdict(set), defaultdict(list)
    for v, slots in g.slots.items():
        partitions[0 if v == g.root else g.cover[v], tuple(slots)].append(v)
        for span, choices in slots.items():
            for c in choices:
                incoming[c].add((v, span))
    incoming[g.root].add((-1, -1))
    index = defaultdict(set)
    circuit = experiment.Circuit()
    stats = Counter()
    ordered = sorted(partitions.items(), key=lambda p: p[0][0] or g.cover[g.root] + 1)
    for (mask, parts), owners in ordered:
        columns = []
        transitions, children = [], []
        addresses = defaultdict(int)
        for i, v in enumerate(owners):
            for addr in incoming[v]:
                addresses[addr] |= 1 << i
        for span in parts:
            column = defaultdict(int)
            for i, v in enumerate(owners):
                for child in g.slots[v][span]:
                    for gate in index[child]:
                        column[gate] |= 1 << i
            grouped = {}
            groups = defaultdict(list)
            for gate, admitted in column.items():
                grouped[admitted] = circuit.accumulate(grouped.get(admitted), gate)
                if trace is not None:
                    groups[admitted].append(gate)
            columns.append(grouped)
            children.append(groups)
        probes = [set(addresses.values())]
        for col in reversed(columns[1:]):
            probes.append({u & v for u in probes[-1] for v in col if u & v})
        current = [((1 << len(owners)) - 1, None)]
        for col, tests in zip(columns, reversed(probes)):
            stats["products"] += len(current) * len(col)
            next_rows = {}
            moves = []
            for prev, a in current:
                for allowed, b in col.items():
                    accepted = prev & allowed
                    if not accepted:
                        continue
                    answers = frozenset(t for t in tests if t & accepted)
                    assert answers
                    rep, total = next_rows.get(answers, (accepted, None))
                    term = circuit.accumulate(a, b, True)
                    next_rows[answers] = rep, circuit.accumulate(total, term)
                    if trace is not None:
                        for gate in children[len(transitions)][allowed]:
                            moves.append((prev, gate, rep))
            current = list(next_rows.values())
            transitions.append(moves)
            stats["max_prefix"] = max(stats["max_prefix"], len(current))
        for accepted, gate in current:
            if not parts:
                gate = 0
            if parts and mask and mask != g.cover[g.root]:
                circuit.mark.append((mask, gate))
            for i, v in enumerate(owners):
                if accepted >> i & 1:
                    index[v].add(gate)
            stats["states"] += int(bool(mask))
        if trace is not None:
            trace.append((mask, parts, transitions, {p: gate or 0 for p, gate in current}))
    root, = index[g.root]
    stats["gates"] = len(circuit.ops)
    return circuit.evaluate(root), stats


def guard_family(n, copies=1):
    # Each special owner forces a star in a pair of slots and accepts
    # terminal shapes 0 and 1. Guards cover those terminal choices jointly.
    free = (0, 1)
    guards = [[free] * (2 * n) + [(0, 2)], [free] * (2 * n) + [(1, 2)]]
    special = [[(0,) if i % n == j else free for i in range(2 * n)] + [free] for j in range(n)]
    tips, nodes = count.boxes((guards + special) * copies)
    block = 4**n
    trees, routes = 3 * block, (n + 8) * block // 2 * copies
    rows = {7 << (3 * i): (trees, routes) for i in range(2 * n + 1)}
    for i in range(2 * n):
        rows[3 << (3 * i)] = trees // 2, (2 * block + (n - 1) * block // 4) * copies
    rows[3 << (6 * n)] = block, (block + n * block // 4) * copies
    rows[5 << (6 * n)] = block, 2 * block * copies
    return tips, nodes, (trees, routes, rows)


def address_family(edited):
    # A and B accept both shapes in the first slot. C accepts only the star.
    # Incoming addresses of A,B,C are initially {0,1},{1,2},{0,2}.
    tips, nodes = count.boxes([((0, 1), (0,)), ((0, 1), (0,)), ((0,), (0,))])
    (a, b, c), = nodes.pop(max(nodes))
    t = max(nodes) + 1
    tips.update({v: f"z{v:05d}".encode() for v in range(t, t + 3)})

    def add(*slots):
        v = len(tips) + len(nodes)
        nodes[v] = slots
        return v

    star = add((t,), (t + 1,), (t + 2,))
    ab = add((add((t,), (t + 1,)),), (t + 2,))
    ac = add((add((t,), (t + 2,)),), (t + 1,))
    x = add((c,) if edited else (a, c), (star,))
    y = add((a, b), (ab,))
    z = add((b, c), (ac,))
    add((x, y, z))
    return tips, nodes


def graph(tips, nodes):
    return experiment.validate({**dict.fromkeys(tips, ()), **nodes}, tips)


def check_truth(g, expected, saved):
    (trees, support), stats = truth_table(g)
    assert trees == expected[0] and support == {k: v[0] for k, v in expected[2].items()}
    for k in ("max_prefix", "states", "products", "gates"):
        assert saved[k] == stats[k], (k, saved[k], stats[k])


def controls(binary, work):
    suite = Suite(binary, work / "controls")
    b14.controls(suite)
    b14.incoming_edit(suite, b14.prefix(8, True))
    rng = random.Random(20261222)
    for i in range(64):
        n = rng.randint(2, 4)
        owners = [[rng.sample(range(5), rng.randint(1, 4)) for _ in range(n)]
                  for _ in range(rng.randint(3, 7))]
        tips, nodes = count.boxes(owners)
        name, expected = f"truth-{i}", count.explicit(tips, nodes)
        suite.check(name, count.protobuf(tips, nodes), expected, tips)
        saved = json.loads((suite.work / name / "RESULT.json").read_bytes())
        check_truth(graph(tips, nodes), expected, saved)
    source = suite.work / "truth-0.pb"
    count.Suite(binary, work / "invalid").reject("missing-suffix", source, "--cover")
    suite.reject("duplicate-cover", source, "--cover")
    print(suite.calls, "control invocations with --cover")


def samples(base, work):
    for name in ("address", "address-edited"):
        tips, nodes = address_family(name.endswith("edited"))
        path = work / (name + ".pb")
        path.write_bytes(count.protobuf(tips, nodes))
        yield name, graph(tips, nodes), path, count.explicit(tips, nodes), tips, ()
    for n, copies in ((1, 1), (2, 23), (4, 1), (8, 1), (16, 1), (32, 1)):
        tips, nodes, expected = guard_family(n, copies)
        if n <= 4:
            assert expected == count.explicit(tips, nodes)
        name = f"guard-{n}" + ("-multiword" if copies > 1 else "")
        path = work / (name + ".pb")
        path.write_bytes(count.protobuf(tips, nodes))
        yield name, graph(tips, nodes), path, expected, tips, ()
    yield from b14.samples(base, work)


def failures(binary, work):
    # A single incoming edge deletion changes the admissible unions.
    source = work / "address.pb"
    out = work / "address-union"
    verify = [binary, "verify-count", "--support", "--suffix", "--result", out, "--source"]

    def reject(args):
        run = subprocess.run(args, capture_output=True, timeout=30)
        assert run.returncode == 2, run

    reject([*verify, work / "address-edited.pb", "--cover"])
    reject([*verify, source])
    path = out / "RESULT.json"
    original = path.read_bytes()
    data = json.loads(original)
    data["suffix"]["cover"]["queries"] += 1
    path.write_text(json.dumps(data, separators=(",", ":")) + "\n")
    reject([*verify, source, "--cover"])
    path.write_bytes(original)
    with (work / "stops.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["case", "mode", "limit", "work", "peak_bytes"])
        for mode, option, limit in (("single", (), 2_000_000), ("union", ("--cover",), 1_000_000)):
            dest = work / ("stop-" + mode)
            run = subprocess.run([binary, "count-topologies", "--support", "--source", work / "guard-32.pb",
                                  "--suffix", *option, "--work", str(limit), "--out", dest],
                                 capture_output=True, timeout=30)
            assert run.returncode == 3 and not dest.exists(), run
            record = json.loads(run.stderr)
            assert record["error"] == "work limit reached"
            table.writerow(["guard-32", mode, limit, record["work"], record["peak_bytes"]])


def main(binary, work, data):
    work.mkdir()
    controls(binary, work)
    with (work / "coverage.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        fields = ("max_prefix", "states", "products", "gates")
        extras = ("partitions", "capped", "layers", "witness_rows", "max_rows", "redundant_rows",
                  "queries", "expanded", "planning_work", "query_work")
        table.writerow(["case", "mode", "support_rows", *fields, *extras, "work", "peak_bytes",
                        "elapsed_ns", "verify_work", "verify_peak_bytes", "verify_elapsed_ns"])
        for name, g, source, expected, tips, identity in samples(data, work):
            modes = ("single", "union") if name != "guard-32" else ("union",)
            for mode in modes:
                union = mode == "union"
                limit = {"guard-32": 2_000_000, "prefix-130": 10_000_000}.get(name)
                args = [*identity, "--suffix", "--support"]
                if union:
                    args.append("--cover")
                if limit:
                    args.extend(("--work", str(limit)))
                out = work / (name + "-" + mode)
                result = b14.measure(binary, source, out, args, False)
                count.check_result(out, source, expected, tips, True)
                replay = b14.measure(binary, source, out, args, True)
                saved = json.loads((out / "RESULT.json").read_bytes())
                stats = saved["suffix"].get("cover", {})
                assert bool(stats) == union
                if union:
                    assert stats["capped"] == int(name == "prefix-130")
                    if name not in ("prefix-130", "guard-16", "guard-32"):
                        check_truth(g, expected, saved)
                if name.startswith("guard-"):
                    n = int(name.split("-")[1])
                    assert saved["max_prefix"] == (1 if union else 2**n)
                if name == "prefix-8-identified":
                    assert saved["max_prefix"] == 255
                if name == "prefix-130":
                    assert saved["max_prefix"] == 2
                if name.startswith("address"):
                    assert saved["max_prefix"] == (1 if union and name == "address" else 2)
                table.writerow([name, mode, len(expected[2]), *(saved[k] for k in fields),
                                *(stats.get(k, 0) for k in extras),
                                *(x[k] for x in (result, replay) for k in ("work", "peak_bytes", "elapsed_ns"))])
            print(name, "support rows", len(expected[2]), "union prefix", saved["max_prefix"])
    failures(binary, work)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b15_suffix.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) == 4 else None)
