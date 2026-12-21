"""Verify the native suffix quotient, B1 outputs and B2 transition proofs.

python3 -B tests/topology_family/b14_suffix.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import json
import random
import subprocess
import sys
from pathlib import Path

import count
from strassen_suffix import prefix, quotient
import experiment


class Suite(count.Suite):
    def invoke(self, name, source, *args, **kwargs):
        return super().invoke(name, source, "--suffix", *args, **kwargs)


def controls(suite):
    count.small(suite)
    count.malformed(suite)
    count.large(suite)
    rng = random.Random(20261221)
    for i in range(64):
        slots = rng.randrange(2, 5)
        parents = [[tuple(rng.sample(range(5), rng.randrange(1, 5))) for _ in range(slots)]
                   for _ in range(rng.randrange(1, 6))]
        tips, nodes = count.boxes(parents)
        suite.check(f"random-{i}", count.protobuf(tips, nodes), count.explicit(tips, nodes), tips)

    # Enough repeated owners to exceed the fixed scratch cap. The same
    # exact upper intersections must work even when planning is skipped.
    tips, nodes = count.boxes([((0,), (0,))] * 5500)
    suite.check("fallback", count.protobuf(tips, nodes), count.explicit(tips, nodes), tips)
    r = json.loads((suite.work / "fallback/RESULT.json").read_bytes())
    assert r["suffix"]["skipped_partitions"] == 1
    data = count.protobuf(*count.boxes([((0,), (0,))]))
    suite.reject("duplicate-option", data, "--suffix")
    suite.reject("incompatible-proof", data, "--proof")


def fixture(g):
    tips = {v: f"t{g.cover[v].bit_length():05d}".encode() for v, slots in g.slots.items() if not slots}
    nodes = {v: tuple(rows.values()) for v, rows in g.slots.items() if rows}
    return tips, nodes


def incoming_edit(suite, g):
    tips, nodes = fixture(g)
    first, second, *_ = next(iter(g.slots[g.root].values()))
    (old,), sibling = nodes[first]
    (added,), _ = nodes[second]
    original = count.explicit(tips, nodes)
    suite.check("identified", count.protobuf(tips, nodes), original, tips)
    # Keep both owners' own slots fixed, and add one edge *into* an owner.
    # This changes the address relation and makes more combinations legal.
    nodes[first] = ((old, added), sibling)
    edited = count.explicit(tips, nodes)
    assert edited[0] == original[0] + 64
    suite.check("edited", count.protobuf(tips, nodes), edited, tips)
    source = suite.work / "edited.pb"
    suite.invoke("identified", source, "--support", failure=True, verify=True)
    result = suite.work / "edited/RESULT.json"
    saved = result.read_bytes()
    obj = json.loads(saved)
    obj["suffix"]["incoming_edges"] -= 1
    result.write_text(json.dumps(obj, separators=(",", ":")) + "\n")
    suite.invoke("edited", source, "--support", failure=True, verify=True)
    result.write_bytes(saved)


def samples(base, work):
    for n, identify in ((8, False), (8, True), (16, False), (130, False)):
        name = f"prefix-{n}" + ("-identified" if identify else "")
        g = prefix(n, identify)
        tips, nodes = fixture(g)
        source = work / (name + ".pb")
        source.write_bytes(count.protobuf(tips, nodes))
        if n >= 16:
            total, routes = 2**n - 1, n * 2**(n - 1)
            rows = {}
            for i in range(n):
                rows[7 << (3 * i)] = (total, routes)
                rows[3 << (3 * i)] = (2**(n - 1) - 1, (n - 1) * 2**(n - 2))
            expected = total, routes, rows
        else:
            expected = count.explicit(tips, nodes)
        yield name, g, source, expected, tips, ()
    if base:
        pins = json.loads((count.ORACLES / "counts.json").read_bytes())
        checked = 0
        for name, (file, pin, mode) in experiment.CASES.items():
            record, table = experiment.audit(name, base)
            assert record == pins[name]
            rows = {}
            for line in table.splitlines():
                bits, trees, raw, _ = line.split("\t")
                rows[int(bits, 16)] = int(trees), int(raw)
            source = base / file
            g, _ = experiment.read(source, pin, mode)
            tips = count.tip_labels(source, experiment.WIRE["fields"])
            expected = record["distinct_topologies"], record["raw"]["routes"], rows
            checked += len(rows)
            yield name, g, source, expected, tips, count.NODE_IDS if mode == "node_id" else ()
        assert checked == 10824


def measure(binary, source, out, args, verify):
    cmd, dest = ("verify-count", "--result") if verify else ("count-topologies", "--out")
    run = subprocess.run([binary, cmd, "--source", source, dest, out, *args],
                         capture_output=True, stdin=subprocess.DEVNULL, timeout=180)
    assert run.returncode == 0, (out, run.stdout, run.stderr[-512:])
    record = json.loads(run.stdout)
    assert record["complete"] is True
    return record


def bounded_prefix(binary, work, source):
    # More than two words of owners. The direct powerset never finishes at
    # this price. Neither producer may publish anything on a resource stop.
    with (work / "stops.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["case", "mode", "limit", "work", "peak_bytes", "elapsed_ns"])
        for method, option, limit in (("physical", (), 10_000_000), ("suffix", ("--suffix",), 7_000_000)):
            out = work / ("limit-" + method)
            run = subprocess.run([binary, "count-topologies", "--source", source, "--out", out,
                                  "--support", "--work", str(limit), *option],
                                 capture_output=True, stdin=subprocess.DEVNULL, timeout=60)
            assert run.returncode == 3 and not out.exists(), run
            row = json.loads(run.stderr)
            assert row["error"] == "work limit reached" and 0 < row["work"] <= limit
            table.writerow(["prefix-130", method, limit, row["work"], row["peak_bytes"], row["elapsed_ns"]])


def main(binary, work, data):
    work.mkdir()
    suite = Suite(binary, work / "controls")
    controls(suite)
    incoming_edit(suite, prefix(8, True))
    print(suite.calls, "control invocations")
    with (work / "suffix.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["case", "mode", "support", "max_prefix", "states", "products", "gates",
                        "work", "peak_bytes", "elapsed_ns", "proof_bytes", "verify_work",
                        "verify_peak_bytes", "verify_elapsed_ns", "planning_work", "peak_plan_bytes"])
        for name, g, source, expected, tips, identity in samples(data, work):
            _, reference, book = quotient(g)
            modes = [("physical", ()), ("proof", ("--proof",)), ("suffix", ("--suffix",))]
            if name == "prefix-130":
                bounded_prefix(binary, work, source)
                base = {"max_prefix": 2**130 - 1}  # Analytic. Never materialize the powerset.
                modes = [("suffix", ("--suffix", "--work", "10000000"))]
            else:
                _, base, _ = experiment.topologies(g)
            for method, option in modes:
                for support in (True, False):
                    if not support and method == "proof":
                        continue
                    out = work / (name + "-" + method + ("" if support else "-count"))
                    args = (*identity, *option, *(("--support",) if support else ()))
                    result = measure(binary, source, out, args, False)
                    count.check_result(out, source, expected, tips, support)
                    saved = json.loads((out / "RESULT.json").read_bytes())
                    replay = measure(binary, source, out, args, True)
                    proof = out / "transitions.bin"
                    assert proof.exists() == (method == "proof")
                    stats = saved.get("suffix", {})
                    assert bool(stats) == (method == "suffix")
                    if stats:
                        for k in book:
                            assert stats[k] == book[k], (name, k, stats[k], book[k])
                        assert 0 < stats["planning_work"] < result["work"]
                    for k in ("max_prefix", "states", "products", "gates"):
                        assert saved[k] == (reference if stats else base)[k], (name, method, k, saved[k])
                    table.writerow([name, method, int(support), saved["max_prefix"], saved["states"],
                                    saved["products"], saved["gates"], result["work"], result["peak_bytes"],
                                    result["elapsed_ns"], proof.stat().st_size if proof.exists() else 0,
                                    replay["work"], replay["peak_bytes"], replay["elapsed_ns"],
                                    stats.get("planning_work", 0), stats.get("peak_plan_bytes", 0)])
            print(name, len(expected[2]), "support rows,", base["max_prefix"], "->", reference["max_prefix"])


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b14_suffix.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) == 4 else None)
