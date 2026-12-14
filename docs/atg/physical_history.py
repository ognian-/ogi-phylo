r"""Verify physical histories and conditional language-switch scores.

From the repository root, build test_plateau_trace and run

    H=../ogi-phylo-results/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union
    T=$(mktemp -d)
    build/test_plateau_trace --chart-replay "$T/source.pb" "$T/trace.jsonl" "$H/source.pb"
    python3 -B docs/atg/physical_history.py --driver build/test_plateau_trace \
        --hamming-trace "$T/trace.jsonl" --out ../ogi-phylo-results/fresh-trace-history

The output directory must be new. --switches-only uses just the archive.
The decoder targets these pinned single-sample, concrete-genome histories.
"""

import argparse
import hashlib
import itertools
import json
import subprocess
import time
from collections import defaultdict
from graphlib import TopologicalSorter
from pathlib import Path

from label_audit import ARCHIVE, SUITE, _fields, check, decode
from sparse_replay import join, pattern_weights


def physical_edges(source):
    edges = {}
    for tag, wire, payload in _fields(source.read_bytes()):
        if tag == 1 and wire == 2:
            ids = {k: v for k, w, v in _fields(payload) if w == 0}
            index, parent, slot, child = (ids.get(k, 0) for k in (1, 2, 3, 4))
            check(index not in edges, "repeated edge")
            edges[index] = parent, slot, child
    return edges


def replay(dataset, out, driver, mode):
    """Replay sequentially and compare exact label, slot and parent identities."""
    folder = SUITE / dataset / "larch"
    events = [
        json.loads(line)
        for line in (folder / "run/LEDGER.jsonl").read_text().splitlines()
    ]
    check(events[0]["event"] == "initial", "no founder")
    pins = [events[0]["source"]]
    previous = pins[0]
    for event in events:
        if event["event"] == "offer-result" and event["accepted"]:
            step = event["result"]
            check(step["previous_source"] == previous, "broken generation chain")
            for selected in step["selected"]:
                check(selected["verified"], "unverified donor")
                pins.append(selected["witness"])
            previous = step["source"]
    historic = json.loads((folder / "cold/PLAN.json").read_text())["source"]
    check(historic == previous, "ledger does not end at chart input")
    chart = json.loads((folder / "cold/RESULT.json").read_text())["chart"][
        "chart_score"
    ]
    paths = []
    for pin in pins:
        p = ARCHIVE / pin["path"].split("/ogi-phylo-results/")[1]
        check(
            hashlib.sha256(p.read_bytes()).hexdigest() == pin["sha256"], "changed input"
        )
        paths.append(p)
    out.mkdir()
    source = out / "source.pb"
    trace = out / "trace.jsonl"
    start = time.monotonic()
    run = subprocess.run(
        [driver, mode, source, trace, *paths],
        capture_output=True,
        text=True,
        check=False,
    )
    elapsed = time.monotonic() - start
    check(run.returncode == 0, f"{dataset} {run.stderr}")
    total = int(run.stdout)
    check(total == chart, "historical chart optimum changed")
    header, *records = map(json.loads, trace.read_text().splitlines())
    check(
        header["schema"] == "larch3-physical-trace-v1" and header["settled"],
        "unsettled",
    )
    check(
        not (header["evicted"] or header["unknown_dags"] or header["dropped"]),
        "incomplete history",
    )
    check(
        header["retained"] == len(records)
        and header["witness_trace"] in {r["id"] for r in records},
        "witness",
    )
    native = {"path": str(source), "sha256": header["source_sha256"]}
    universe, keys = {}, {}
    options, arcs, _ = decode(native, universe, keys, source=True)
    old_options, old_arcs, _ = decode(
        historic, universe, keys, source=False, tree=False
    )
    check(
        old_arcs == arcs and old_options.keys() == options.keys(),
        "changed grammar rights",
    )
    edges = physical_edges(source)
    check(len(edges) == header["edges"], "edge count")
    inputs = [r for r in records if r["kind"] in {"founder", "donor"}]
    check(len(inputs) == len(pins), "lost original donor")
    count = 0
    for row, pin in zip(inputs, pins, strict=True):
        local, wanted, _ = decode(pin, universe, keys, source=False)
        got = set()
        indices = set()
        origins = set()
        for parent, inc, choices in row["stars"]:
            for slot, edge, child, original in choices:
                check(edges[edge] == (parent, slot, child), "wrong physical slot/child")
                got.add((parent, child))
                indices.add(edge)
                origins.add(original)
            if inc is None:
                check(parent not in options and len(choices) == 1, "UA")
            else:
                check(edges[inc][2] == parent, "wrong incoming edge")
                incoming, groups = local[parent]
                check(incoming == {edges[inc][0]}, "wrong incoming star")
                check(
                    len(groups) == len(choices)
                    and {next(iter(g)) for g in groups} == {v[2] for v in choices},
                    "wrong sibling tuple",
                )
                count += 1
        check(
            all(inc is None or inc in indices for _, inc, _ in row["stars"]),
            "dangling incoming edge",
        )
        check(
            got == wanted
            and len(got) == row["selected"]
            and origins == set(range(len(wanted))),
            "wrong donor",
        )
    (out / "pins.json").write_text(
        json.dumps({"archive": historic, "inputs": pins}, indent=2) + "\n"
    )
    summary = [
        dataset,
        len(inputs),
        len(edges),
        count,
        total,
        header["generation"],
        header["remaps"],
        header["folds"],
        header["work"],
        header["peak_bytes"],
        round(elapsed, 4),
    ]
    return summary, header, records, universe, keys, options, edges


def verify_chart(final, universe, keys, options, edges):
    """Check all actual slots on one connected parse and reprice from the leaves."""
    ref = universe["reference"]
    states = {node: dict(k[2]) for k, node in keys.items() if k[0] == "leaf"}
    (root,) = (n for k, n in keys.items() if k[0] == "root")
    weights = pattern_weights(states, ref)
    stars = {p: (inc, slots) for p, inc, slots in final["stars"]}
    check(len(stars) == len(final["stars"]) and stars[root][0] is None, "bad UA")
    order = TopologicalSorter()
    seen = set()
    for parent, (inc, slots) in stars.items():
        check({s for s, *_ in slots} == set(range(len(slots))), "incomplete slot set")
        check(
            len(slots) == (1 if parent == root else len(options[parent][1])),
            "partial tuple",
        )
        for slot, edge, child, original in slots:
            check(
                edge == original and edges[edge] == (parent, slot, child),
                "wrong physical slot/child",
            )
            check(
                child not in seen and (child in states or stars[child][0] == edge),
                "repeated child or false incoming",
            )
            seen.add(child)
            order.add(parent, child)
    check(seen == (states.keys() | stars.keys()) - {root}, "missing node")
    profiles = {
        n: (tuple(sorted((s, m) for s, m in d.items() if s in weights)), 0)
        for n, d in states.items()
    }
    total = None
    for n in order.static_order():
        if n in states:
            continue
        selected = [profiles[c] for _, _, c, _ in stars[n][1]]
        if n == root:
            ((mask, subtotal),) = selected
            total = subtotal + sum(weights[s] for s, m in mask if not m & ref[s])
        else:
            profiles[n] = join(selected, ref, weights)[:2]
    check(total == final["TOTAL"], "independent Fitch mismatch")
    return total


def panel(dataset, out, driver):
    cached = replay(dataset, out / "replay" / dataset, driver, "--replay")
    summary, old, records = cached[:3]
    del cached
    result, h, rows, universe, keys, options, edges = replay(
        dataset, out / "chart" / dataset, driver, "--chart-replay"
    )
    check(h["source_sha256"] == old["source_sha256"], "different grammar")
    final = next(r for r in rows if r["id"] == h["witness_trace"])
    previous = next(r for r in records if r["id"] == old["witness_trace"])
    check(
        final["kind"] == "chart" and previous["kind"] == "donor",
        "unexpected replay modes",
    )
    total = verify_chart(final, universe, keys, options, edges)
    check(previous["TOTAL"] == total == result[4], "differing endpoints")
    partition = {node: k[1] for k, node in keys.items() if k[0] == "inner"}

    def rights(row):
        return {e for _, _, slots in row["stars"] for _, e, _, _ in slots}

    def shape(row):
        return sorted(partition[n] for n, inc, _ in row["stars"] if inc is not None)

    def tuples(row):
        return {
            (p, i, tuple(sorted(v[1] for v in s)))
            for p, i, s in row["stars"]
            if i is not None
        }

    observed = set().union(*(tuples(r) for r in records))
    return summary, [
        dataset,
        total,
        len(final["stars"]) - 1,
        len(tuples(final) - observed),
        int(rights(previous) == rights(final)),
        int(shape(previous) == shape(final)),
        h["work"],
        h["peak_bytes"],
    ]


def solve(universe, keys, options, arcs, support):
    """Condition on incoming edge and parent color. One color contract per complete star."""
    ref = universe["reference"]
    states = {node: dict(k[2]) for k, node in keys.items() if k[0] == "leaf"}
    weights = pattern_weights(states, ref)
    (root,) = (v for k, v in keys.items() if k[0] == "root")
    order = TopologicalSorter()
    for p, c in arcs:
        order.add(p, c)
    table = {}
    leaves = {
        n: {tuple((s, m) for s, m in sorted(d.items()) if s in weights): ((0, 0),)}
        for n, d in states.items()
    }

    def rows(n, p, color):
        if n in leaves:
            return leaves[n].items()
        return table[n, p, color].items()

    def pareto(prices):
        # For a fixed incoming edge, parent color and complete mask tuple,
        # only the cheapest entry at each budget matters. The last bucket
        # keeps the unrestricted optimum with minimum switches on ties.
        best = {}
        for price, changes in prices:
            level = min(changes, 3)
            v = price, changes
            best[level] = min(best.get(level, v), v)
        front = []
        for level in sorted(best):
            item = best[level]
            if not front or item[0] < front[-1][0]:
                front.append(item)
        return tuple(front)

    finals = []
    for n in order.static_order():
        if n in leaves or n == root:
            continue
        incoming, _ = options[n]
        offered = support[n]
        allowed = defaultdict(set)
        for (p, _), colors in offered.items():
            allowed[p].update(colors)
        for p in incoming:
            for color in allowed[p]:
                table[n, p, color] = {}
        for (p, t), colors in offered.items():
            for child_color in colors:
                for sel in itertools.product(*(rows(c, n, child_color) for c in t)):
                    profile, extra, *_ = join([(m, 0) for m, _ in sel], ref, weights)
                    pool = ((extra, 0),)
                    for _, sub in sel:
                        pool = pareto((x + y, i + j) for x, i in pool for y, j in sub)
                    for parent_color in allowed[p]:
                        change = int(parent_color != child_color)
                        out = table[n, p, parent_color]
                        out[profile] = pareto(
                            itertools.chain(
                                out.get(profile, ()), ((x, i + change) for x, i in pool)
                            )
                        )
        if root in incoming:
            for color in allowed[root]:
                finals.extend(
                    (cost + sum(weights[s] for s, m in mask if not m & ref[s]), changes)
                    for mask, costs in rows(n, root, color)
                    for cost, changes in costs
                )
    return {
        str(k): min((cost, changes) for cost, changes in finals if changes <= k)
        for k in (0, 1, 2)
    } | {"unrestricted": min(finals)}


def hamming(trace=None):
    folder = (
        ARCHIVE / "startmat-hamming-one.js9vnYuf" / "historical-best-graft-source-union"
    )
    pins = json.loads((folder / "PLAN.json").read_text())["inputs"]
    receipt = json.loads((folder / "FINAL.json").read_text())
    universe, keys = {}, {}
    options, arcs, _ = decode(receipt["source"], universe, keys, source=True)
    support = defaultdict(lambda: defaultdict(set))
    all_arcs = set()
    for index, pin in enumerate(pins):
        local, edges, _ = decode(pin, universe, keys, source=False, tree=False)
        all_arcs.update(edges)
        for n, (incoming, groups) in local.items():
            for t in itertools.product(*groups):
                for parent in incoming:
                    support[n][parent, tuple(sorted(t))].add(index)
    check(options.keys() == support.keys() and arcs == all_arcs, "unexplained union")
    results = solve(universe, keys, options, arcs, support)
    check(
        results["unrestricted"] == (receipt["native_chart"]["chart_score"], 2),
        "unexpected optimum",
    )
    check(
        [results[str(k)][0] for k in (0, 1, 2)] == [59422, 59421, 59420],
        "switch calibration changed",
    )
    result = {
        "inputs": pins,
        "source": receipt["source"],
        "cap_to_total_and_used_switches": results,
    }
    if trace:
        header, row = map(json.loads, trace.read_text().splitlines())
        check(
            header["source_sha256"] == receipt["source"]["sha256"]
            and header["settled"]
            and header["unknown_dags"] == 1
            and row["kind"] == "chart"
            and header["witness_trace"] == row["id"],
            "expected one fresh traceback of the frozen union",
        )
        edges = physical_edges(folder / "source.pb")
        total = verify_chart(row, universe, keys, options, edges)
        check(total == results["unrestricted"][0], "native Hamming optimum changed")
        missing = 0
        for node, incoming, slots in row["stars"]:
            if incoming is not None:
                children = tuple(sorted(c for _, _, c, _ in slots))
                missing += (edges[incoming][0], children) not in support[node]
        result["native_trace"] = {
            "total": total,
            "internal_stars": len(row["stars"]) - 1,
            "absent_from_both_input_languages": missing,
            "trace_sha256": hashlib.sha256(trace.read_bytes()).hexdigest(),
        }
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--driver", type=Path)
    parser.add_argument("--switches-only", action="store_true")
    parser.add_argument("--hamming-trace", type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    if not args.switches_only and (not args.driver or ARCHIVE not in out.parents):
        parser.error("supply --driver and a fresh --out under ../ogi-phylo-results")
    out.mkdir()
    (out / "hamming.json").write_text(
        json.dumps(hamming(args.hamming_trace), indent=2) + "\n"
    )
    if args.switches_only:
        return
    (out / "replay").mkdir()
    (out / "chart").mkdir()
    with (
        (out / "native-history.tsv").open("x") as native,
        (out / "chart-history.tsv").open("x") as chart,
    ):
        print(
            "dataset",
            "trees",
            "edges",
            "tree_stars",
            "TOTAL",
            "generation",
            "remaps",
            "folds",
            "trace_work",
            "trace_peak_bytes",
            "native_seconds",
            sep="\t",
            file=native,
        )
        print(
            "dataset",
            "total",
            "internal_stars",
            "unsupported",
            "same_physical",
            "same_named_topology",
            "trace_work",
            "trace_peak_bytes",
            sep="\t",
            file=chart,
        )
        for n in range(1, 11):
            a, b = panel(f"d{n}", out, args.driver.resolve())
            print(*a, sep="\t", file=native, flush=True)
            print(*b, sep="\t", file=chart, flush=True)


if __name__ == "__main__":
    main()
