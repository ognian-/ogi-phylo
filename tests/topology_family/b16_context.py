"""Compare B15, B16 and the generator plan on exact languages, counts and supports.

python3 -B tests/topology_family/b16_context.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import json
import random
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

import b15_suffix_context as prior
from b15_suffix import b14, count, graph, samples, truth_table


def reference(g, expected):
    """Build the accepting automaton independently by minimizing B15.

    This starts from the complete suffix truth table, has no inside/test
    generator pass, and reconstructs and checks every accepted rectangle.
    """
    trace = []
    actual, _ = truth_table(g, trace)
    assert actual == (expected[0], {m: x for m, (x, _) in expected[2].items()})
    labels, renamed, _ = prior.minimize(trace)
    checked, _, states, gates, _, width, transitions, *_ = prior.replay(trace, labels, renamed)
    assert actual == checked
    spans = {m: i for i, m in enumerate(sorted(set(g.cover.values())))}
    spans[0] = len(spans)
    parts = {}
    for (m, slots, moves, ends), layers in zip(trace, renamed, strict=True):
        key = spans[m], tuple(spans[s] for s in slots)
        assert key not in parts
        table = []
        for s, edges, (before, after) in zip(slots, moves, layers, strict=True):
            rules = {}
            for i, x, j in edges:
                pair = before[i], labels[s, x]
                assert rules.setdefault(pair, after[j]) == after[j]
            table.append(rules)
        final = {labels[m, x] for x in ends.values()}
        assert len(table) == len(slots) and (table or final == {0})
        parts[key] = table, final
    return parts, states, gates, width, transitions


def read_trace(body):
    """Read the actual native language before gate-level column sharing."""
    stream = iter(body.splitlines())
    line = next(stream, None)
    while line is not None:
        tag, m, n = line.split('\t')
        assert tag == "P"
        slots, layers, final = [], [], {}
        line = next(stream)
        for _ in range(int(n)):
            tag, x = line.split('\t')
            assert tag == "L"
            slots.append(int(x))
            rules = {}
            line = next(stream)
            while line.startswith("T\t"):
                p, c, q = map(int, line.split('\t')[1:])
                assert (p, c) not in rules
                rules[p, c] = q
                line = next(stream)
            layers.append(rules)
        while line is not None and line.startswith("M\t"):
            p, q = map(int, line.split('\t')[1:])
            assert p not in final
            final[p] = q
            line = next(stream, None)
        assert final
        yield (int(m), tuple(slots)), layers, final


def isomorphic(body, oracle):
    """Check all defined and missing edges under a bijection of local labels."""
    parts, states, _, _, transitions = oracle
    pending = set(parts)
    maps = defaultdict(dict)
    edges = 0
    for key, layers, final in read_trace(body):
        assert key in pending
        pending.remove(key)
        expected, outputs = parts[key]
        m, slots = key
        current = {0: 0}
        for s, native, target in zip(slots, layers, expected, strict=True):
            following = {}
            domain = set()
            for (p, x), q in native.items():
                answer = current[p], maps[s][x]
                domain.add(answer)
                assert answer in target
                assert following.setdefault(q, target[answer]) == target[answer]
            # Equality of domains checks every rejection without listing it.
            assert len(native) == len(domain) and domain == target.keys()
            assert len(following) == len(set(following.values()))
            current = following
            edges += len(native)
        assert current.keys() == final.keys() and set(current.values()) == outputs
        for p, y in final.items():
            assert maps[m].setdefault(y, current[p]) == current[p]
    assert not pending and edges == transitions
    for mapping in maps.values():
        assert len(mapping) == len(set(mapping.values()))
        assert set(mapping) == set(range(len(mapping)))
    assert sum(map(len, maps.values())) == states + 1


class Suite(count.Suite):
    def __init__(self, binary, work, generators):
        super().__init__(binary, work)
        self.args = ("--contexts",) + (("--generators",) if generators else ())

    def invoke(self, name, source, *args, **kwargs):
        return super().invoke(name, source, *self.args, *args, **kwargs)


def controls(binary, work):
    for grouped in (False, True):
        suite = Suite(binary, work / ("controls-gen" if grouped else "controls-raw"), grouped)
        count.small(suite)
        count.malformed(suite)
        count.large(suite)
        suite.reject("duplicate", suite.work / "names.pb", "--contexts")
        for other in ("--proof", "--suffix", "--lift", "--moments"):
            suite.reject("incompatible-" + other, suite.work / "names.pb", other)
        tips, nodes = count.boxes([((0,), (0,))] * 5500)
        suite.check("wide", count.protobuf(tips, nodes), count.explicit(tips, nodes), tips)
        assert (suite.work / "wide/contexts.tsv").read_text() == "B15\n"
        # Late overflow. Eleven Boolean generators suffice, but identifying
        # siblings force 2047 distinct prefix classes. Discard all gates
        # and partial transitions before starting B15 from scratch.
        tips, nodes = b14.fixture(b14.prefix(11, True))
        suite.check("late", count.protobuf(tips, nodes), count.explicit(tips, nodes), tips)
        late = json.loads((suite.work / "late/RESULT.json").read_bytes())
        assert late["contexts"]["fallback"] and late["max_prefix"] == 2047
        assert bool(late["contexts"]["arithmetic_work"]) == grouped
        assert (suite.work / "late/contexts.tsv").read_text() == "B15\n"
        # One named display and four physical routes. A formal Boolean
        # union must never manufacture an extra display or delete routes.
        tips, nodes = count.boxes([((0, 4), (0, 4))])
        expected = count.explicit(tips, nodes)
        assert expected[:2] == (1, 4)
        suite.check("duplicates", count.protobuf(tips, nodes), expected, tips)
        rng = random.Random(320032)
        for i in range(96):
            n = rng.randint(2, 5)
            tips, nodes = count.boxes([[rng.sample(range(5), rng.randint(1, 4)) for _ in range(n)]
                                      for _ in range(rng.randint(3, 8))])
            name = f"literal-{i}"
            expected = count.explicit(tips, nodes)
            suite.check(name, count.protobuf(tips, nodes), expected, tips)
            isomorphic((suite.work / name / "contexts.tsv").read_text(), reference(graph(tips, nodes), expected))
        # Add just one incoming edge. None of the edited child's own
        # choices changes, but 64 additional whole trees become possible.
        g = b14.prefix(8, True)
        tips, nodes = b14.fixture(g)
        first, second, *_ = next(iter(g.slots[g.root].values()))
        (old,), sibling = nodes[first]
        (added,), _ = nodes[second]
        original = count.explicit(tips, nodes)
        suite.check("identified", count.protobuf(tips, nodes), original, tips)
        nodes[first] = ((old, added), sibling)
        edited = count.explicit(tips, nodes)
        assert edited[0] == original[0] + 64
        suite.check("edited", count.protobuf(tips, nodes), edited, tips)
        isomorphic((suite.work / "edited/contexts.tsv").read_text(), reference(graph(tips, nodes), edited))
        suite.invoke("identified", suite.work / "edited.pb", "--support", failure=True, verify=True)
        print(suite.calls, "control invocations", suite.args, flush=True)
    count.Suite(binary, work / "invalid").reject("missing", suite.work / "names.pb", "--generators")


def failures(binary, work, oracle):
    out = work / "address-gen"
    source = work / "address.pb"
    verify = [binary, "verify-count", "--support", "--contexts", "--result", out, "--source"]

    def reject(args):
        run = subprocess.run(args, capture_output=True, timeout=30)
        assert run.returncode == 2, run

    reject([*verify, work / "address-edited.pb", "--generators"])
    reject([*verify, source])
    path = out / "contexts.tsv"
    original = path.read_text()
    lines = original.splitlines(keepends=True)
    lines.pop(next(i for i, s in enumerate(lines) if s.startswith("T\t")))
    shorter = "".join(lines)
    path.write_text(shorter)
    reject([*verify, source, "--generators"])
    try:
        isomorphic(shorter, oracle)
    except AssertionError:
        pass
    else:
        raise AssertionError("independent language checker missed a lost edge")
    path.write_text(original)
    path = out / "RESULT.json"
    original = path.read_bytes()
    data = json.loads(original)
    data["contexts"]["probes"] += 1
    path.write_text(json.dumps(data, separators=(",", ":")) + "\n")
    reject([*verify, source, "--generators"])
    path.write_bytes(original)
    with (work / "stops.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["case", "mode", "limit", "work", "peak_bytes"])
        for mode, option in (("raw", ()), ("gen", ("--generators",))):
            dest = work / ("stop-" + mode)
            limit = 8_000_000
            run = subprocess.run([binary, "count-topologies", "--support", "--source", work / "prefix-130.pb",
                                  "--contexts", *option, "--work", str(limit), "--out", dest],
                                 capture_output=True, timeout=30)
            assert run.returncode == 3 and not dest.exists(), run
            record = json.loads(run.stderr)
            assert record["error"] == "work limit reached"
            table.writerow(["prefix-130", mode, limit, record["work"], record["peak_bytes"]])


def main(binary, work, data):
    work.mkdir()
    controls(binary, work)
    with (work / "context.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        fields = ("max_prefix", "states", "products", "gates")
        extras = ("raw", "boolean_peak", "probes", "removed", "grouped", "transitions",
                  "inside_work", "outside_work", "arithmetic_work")
        table.writerow(["case", "mode", "support_rows", *fields, "fallback", *extras, "trace_bytes",
                        "isomorphism", "work", "peak_bytes", "elapsed_ns", "verify_work",
                        "verify_peak_bytes", "verify_elapsed_ns"])
        for name, g, source, expected, tips, identity in samples(data, work):
            # Literal suffix probes are exponential on the largest guards.
            use_formula = name in ("guard-16", "guard-32", "prefix-130")
            oracle = None if use_formula else reference(g, expected)
            if name == "address":
                address = oracle
            for mode, option in (("B15", ("--suffix", "--cover")), ("raw", ("--contexts",)),
                                 ("gen", ("--contexts", "--generators"))):
                args = [*identity, *option, "--support"]
                out = work / (name + "-" + mode)
                result = b14.measure(binary, source, out, args, False)
                count.check_result(out, source, expected, tips, True)
                replay = b14.measure(binary, source, out, args, True)
                saved = json.loads((out / "RESULT.json").read_bytes())
                stats = saved.get("contexts", {})
                assert bool(stats) == (mode != "B15")
                trace = out / "contexts.tsv"
                assert trace.exists() == bool(stats)
                witness = False
                if stats:
                    assert stats["generators"] == (mode == "gen")
                    assert stats["fallback"] == (mode == "raw" and (use_formula or name == "prefix-16"))
                    if stats["fallback"]:
                        assert trace.read_text() == "B15\n"
                        assert all(saved[k] == old[k] for k in fields)
                    elif oracle is not None:
                        _, states, gates, width, transitions = oracle
                        isomorphic(trace.read_text(), oracle)
                        witness = True
                        assert saved["states"] == states and saved["max_prefix"] == width
                        assert stats["transitions"] == transitions
                        if mode == "gen":
                            assert saved["gates"] == gates
                    if name.startswith("guard-"):
                        assert saved["max_prefix"] == 1
                    if name == "prefix-8-identified":
                        assert saved["max_prefix"] == 255
                    if name == "prefix-130":
                        assert saved["max_prefix"] == 2
                else:
                    old = saved
                table.writerow([name, mode, len(expected[2]), *(saved[k] for k in fields),
                                int(stats.get("fallback", False)), *(stats.get(k, 0) for k in extras),
                                trace.stat().st_size if trace.exists() else 0, int(witness),
                                *(x[k] for x in (result, replay) for k in ("work", "peak_bytes", "elapsed_ns"))])
                stream.flush()
            print(name, "support rows", len(expected[2]), "generated states", saved["states"], flush=True)
    failures(binary, work, address)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b16_context.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) == 4 else None)
