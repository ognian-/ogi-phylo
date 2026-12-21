"""Audit synchronized native route moments before and after the signature fold.

python3 -B tests/topology_family/b14_moments.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import json
import random
import sys
from pathlib import Path

import count
from b14_moments_witness import choose, encode, maximum, replay
from b14_suffix import measure, samples
from strassen_moments import check_small, fixture, fold, moments


class Suite(count.Suite):
    def invoke(self, name, source, *args, **kwargs):
        return super().invoke(name, source, "--moments", *args, **kwargs)


def receipt(folder):
    with (folder / "moments.tsv").open() as stream:
        raw, folded = csv.DictReader(stream, delimiter="\t")
    assert (raw["graph"], folded["graph"]) == ("raw", "signature_fold")
    return raw, folded


def verify_row(row, graph, powers, distinct):
    r, s, t = powers
    assert int(row["nodes"]) == len(graph.slots)
    assert (r, s, t) == tuple(int(row[k]) for k in ("routes", "square", "cube"))
    assert 2 * int(row["pairs"]) == s - r >= 0
    assert 6 * int(row["triples"]) == t - 3 * s + 2 * r >= 0
    unique_or_double = t - 3 * s + 2 * r == 0
    assert row["distinct"] == (str(distinct) if unique_or_double else "-")
    for k in range(1, 4):
        assert int(row[f"states{k}"]) + int(row[f"products{k}"]) <= int(row["tuple_limit"])
    return unique_or_double


def controls(suite):
    count.small(suite)
    count.malformed(suite)
    count.large(suite)

    # Same R and M2, different M3 and different distinct counts.
    rng = random.Random(20261221)
    cases = {f"repeated-{i}": [[(k,), (0,)] for k, n in enumerate(sizes) for _ in range(n)]
             for i, sizes in enumerate(((3, 3), (4, 1, 1)))}
    cases["disjoint"] = [[(i,), (0,)] for i in range(3)]
    for i in range(64):
        slots = rng.randrange(2, 5)
        cases[f"random-{i}"] = [[tuple(rng.sample(range(5), rng.randrange(1, 5))) for _ in range(slots)]
                                for _ in range(rng.randrange(1, 6))]
    for name, parents in cases.items():
        tips, nodes = count.boxes(parents)
        graph = fixture(parents)
        expected = count.explicit(tips, nodes)
        suite.check(name, count.protobuf(tips, nodes, reorder=True), expected, tips, support=False)
        for g, row in zip((graph, fold(graph)), receipt(suite.work / name), strict=True):
            histogram, powers = check_small(g)
            assert len(histogram) == expected[0]
            verify_row(row, g, powers, expected[0])
            candidate, value = choose(g, powers[1:])
            witness, best, _ = maximum(g)
            assert replay(g, encode(g, candidate)) == value
            assert replay(g, encode(g, witness)) == best == max(histogram.values())
    # Support mode must still use the deterministic physical-parent counter.
    assert not json.loads((suite.work / "names/RESULT.json").read_bytes())["moment_shortcut"]

    tips, nodes = count.boxes([[(0, 4)] * 64])
    data = count.protobuf(tips, nodes)
    rows = {7 << (3 * i): (1, 2**64) for i in range(64)}
    suite.check("duplicates", data, (1, 2**64, rows), tips, support=False)
    raw, folded = receipt(suite.work / "duplicates")
    for k, key in enumerate(("routes", "square", "cube"), 1):
        assert int(raw[key]) == 2**(64 * k) and int(folded[key]) == 1
    assert raw["distinct"] == "-" and folded["distinct"] == "1"
    suite.reject("duplicate-option", data, "--moments")
    suite.reject("incompatible-suffix", data, "--suffix")
    suite.reject("incompatible-proof", data, "--proof")
    suite.reject("low-limit", data, "--max-limbs", "1")
    # R fits in three limbs. M2 does not. A hard arithmetic stop must
    # publish nothing. Skipping the diagnostic by tuple cap is recoverable.
    suite.reject("square-limit", data, "--max-limbs", "3")
    assert not list(suite.work.glob("square-limit.tmp.*"))
    suite.check("square-skip", data, (1, 2**64, rows), tips, "--max-limbs", "3",
                "--tuple-limit", "1", support=False)
    suite.reject("double-cap", data, "--tuple-limit", "1", "--tuple-limit", "2")

    # Exact unambiguity at the M2 boundary. One fewer tuple requires fallback.
    raw, _ = receipt(suite.work / "disjoint")
    limit = int(raw["states2"]) + int(raw["products2"])
    tips, nodes = count.boxes(cases["disjoint"])
    source = suite.work / "disjoint.pb"
    for cap in (1, limit - 1, limit):
        name = f"budget-{cap}"
        suite.check(name, source, count.explicit(tips, nodes), tips, "--tuple-limit", str(cap), support=False)
        raw, _ = receipt(suite.work / name)
        assert raw["cube"] == "-" and (raw["square"] != "-") == (cap == limit)
        saved = json.loads((suite.work / name / "RESULT.json").read_bytes())
        assert saved["moment_shortcut"] is (cap == limit)
    suite.invoke("disjoint", source, "--tuple-limit", "1", verify=True, failure=True)
    artifact = suite.work / "disjoint/moments.tsv"
    saved = artifact.read_bytes()
    for changed in (saved[:-1], saved.replace(b"raw", b"RAW"), saved + b"\n", saved[:-2] + b"2\n"):
        artifact.write_bytes(changed)
        suite.invoke("disjoint", source, verify=True, failure=True)
    artifact.write_bytes(saved)
    suite.invoke("disjoint", source, verify=True)


def main(binary, work, data):
    work.mkdir()
    suite = Suite(binary, work / "controls")
    controls(suite)
    print(suite.calls, "control invocations", flush=True)
    with (work / "moments.tsv").open("w") as results, (work / "cost.tsv").open("w") as timing:
        table = None
        costs = csv.writer(timing, delimiter="\t", lineterminator="\n")
        costs.writerow("case mode support shortcut work peak_bytes elapsed_ns receipt_bytes "
                       "verify_work verify_peak_bytes verify_elapsed_ns".split())
        for name, graph, source, expected, tips, identity in samples(data, work):
            # This adversarial suffix example needs 2^130-1 physical
            # prefixes on fallback. Only test a bounded abort here.
            if name == "prefix-130":
                suite.reject("prefix-cap", source, "--tuple-limit", "1", "--work", "5000000")
                continue
            unique = False
            powers = [(g, moments(g, 3)) for g in (graph, fold(graph))]
            for method, option in (("physical", ()), ("moments", ("--moments",))):
                for support in (False, True):
                    out = work / (name + "-" + method + ("-support" if support else ""))
                    args = (*identity, *option, *(("--support",) if support else ()))
                    result = measure(binary, source, out, args, False)
                    count.check_result(out, source, expected, tips, support)
                    saved = json.loads((out / "RESULT.json").read_bytes())
                    replay = measure(binary, source, out, args, True)
                    size = 0
                    if option:
                        for (g, values), row in zip(powers, receipt(out), strict=True):
                            unique |= verify_row(row, g, values, expected[0])
                            if not support:
                                if table is None:
                                    table = csv.DictWriter(results, fieldnames=["case", *row],
                                                           delimiter="\t", lineterminator="\n")
                                    table.writeheader()
                                table.writerow(dict(case=name, **row))
                        assert saved["moment_shortcut"] == (unique and not support)
                        size = (out / "moments.tsv").stat().st_size
                    costs.writerow([name, method, int(support), int(saved.get("moment_shortcut", False)),
                                    result["work"], result["peak_bytes"], result["elapsed_ns"], size,
                                    replay["work"], replay["peak_bytes"], replay["elapsed_ns"]])
            print(name, len(expected[2]), "support rows, recovered by moments", unique, flush=True)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b14_moments.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) == 4 else None)
