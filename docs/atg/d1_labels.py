"""Reprice stored genomes on pinned physical trees. Run with --out NEW_DIR."""

import argparse
import gzip
import hashlib
import itertools
import json
from collections import Counter, defaultdict
from fractions import Fraction
from graphlib import TopologicalSorter
from pathlib import Path

from label_audit import ARCHIVE, check, decode
from physical_history import physical_edges, verify_chart

TRACES = ARCHIVE / "atg-grammar.a2rMLQZE" / "traces"
BITS = (1, 2, 4, 8)
INDEX = {b: i for i, b in enumerate(BITS)}
VOTE = [[int(bool(m & b)) for b in BITS] for m in range(16)]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text())


def stars(row, edges, options, root, leaves):
    """Check all choices, returning complete incoming and outgoing stars."""
    result = {}
    seen = set()
    for node, inc, slots in row["stars"]:
        check(node not in result and ((node == root) == (inc is None)), "root")
        if inc is not None:
            check(edges[inc][2] == node, "incorrect incoming")
        count = 1 if node == root else len(options[node][1])
        check(sorted(x[0] for x in slots) == list(range(count)), "partial tuple")
        for slot, edge, child, _ in slots:
            check(edges[edge] == (node, slot, child), "incorrect outgoing")
            check(child not in seen, "duplicate child")
            seen.add(child)
        result[node] = inc, tuple(sorted(x[1] for x in slots))
    check(root in result and seen == (leaves | result.keys()) - {root}, "coverage")
    check(len(seen) == row["selected"], "selection size")
    for node, (inc, _) in result.items():
        if node != root:
            check(inc in result[edges[inc][0]][1], "detached star")
    return result


def group_sites(leaves, ref):
    """Exact leaf + UA classes, retaining every original coordinate."""
    columns = [[] for _ in ref]
    for node, state in leaves.items():
        for s, m in state.items():
            columns[s].append((node << 4) | m)
    groups = defaultdict(list)
    for s, col in enumerate(columns):
        groups[ref[s], tuple(col)].append(s)
    return {s: sites for sites in groups.values() if len(sites) > 1 for s in sites}


def variation(label, repeated, ref):
    # For every class with a nonreference label, keep A,C,G,T frequencies.
    # Untouched classes have only the reference state.
    hist = {}
    for s, m in label.items():
        if s in repeated:
            sites = repeated[s]
            counts = hist.setdefault(sites[0], [0] * 4)
            counts[INDEX[m]] += 1
    for s, counts in hist.items():
        counts[INDEX[ref[s]]] += len(repeated[s]) - sum(counts)
    return hist


def response(votes):
    best = max(votes)
    return sum(bit for bit, n in zip(BITS, votes, strict=True) if n == best)


def shift(counts, remove, add=0):
    return [counts[i] - VOTE[remove][i] + VOTE[add][i] for i in range(4)]


def collect(children, ref):
    # Each incoming side contributes one vote for each of its minimizing
    # states. Absent entries vote for the reference alone.
    degree = len(children)
    votes = {}
    for child in children:
        for s, m in child.items():
            if s not in votes:
                votes[s] = [degree * b for b in VOTE[ref[s]]]
            votes[s] = shift(votes[s], ref[s], m)
    return votes


def excess(votes, degree, label, ref, detail=None):
    """Exact one-node forcing cost. Other internal labels remain free."""
    cost = 0
    for s, v in votes.items():
        stored = label.get(s, ref[s])
        delta = max(v) - v[INDEX[stored]]
        cost += delta
        if detail is not None:
            best = response(v)
            if delta or best.bit_count() > 1:
                detail.append([s + 1, stored, best, delta])
    for s, mask in label.items():
        if s not in votes:
            cost += degree
            if detail is not None:
                detail.append([s + 1, mask, ref[s], degree])
    return cost


def replace_exterior(votes, degree, label, old, new, ref, cost):
    for s in old.keys() | new.keys():
        a, b = old.get(s, ref[s]), new.get(s, ref[s])
        if a == b:
            continue
        v = votes.get(s) or [degree * bit for bit in VOTE[ref[s]]]
        index = INDEX[label.get(s, ref[s])]
        cost += max(shift(v, a, b)) - max(v) + VOTE[a][index] - VOTE[b][index]
    return cost


def messages(selected, edges, root, leaves, labels, ref, colors):
    children = {p: [edges[e][2] for e in t] for p, (_, t) in selected.items()}
    (top,) = children[root]
    order = list(TopologicalSorter(children).static_order())
    up, switches = dict(leaves), {}
    total = literal = 0
    for n in order:
        if n in leaves:
            continue
        for c in children[n]:
            a, b = labels[n], labels[c]
            literal += sum(a.get(s) != b.get(s) for s in a.keys() | b.keys())
        if n == root:
            continue
        count = len(children[n])
        votes = collect([up[c] for c in children[n]], ref)
        total += sum(count - max(v) for v in votes.values())
        up[n] = {s: m for s, v in votes.items() if (m := response(v)) != ref[s]}
        # Recolor only a fixed physical tree. Empty local support is an
        # obstruction, never a free donor change.
        costs = {}
        for color in colors[n]:
            value = 0
            for c in children[n]:
                if c not in leaves:
                    if not switches[c]:
                        break
                    value += min(x + (color != k) for k, x in switches[c].items())
            else:
                costs[color] = value
        switches[n] = costs
    ua = sum(not m & ref[s] for s, m in up[top].items())
    metrics = {
        "free": total + ua,
        "free_ua": ua,
        "literal": literal,
        "literal_ua": len(labels[top]),
        "switches": min(switches[top].values(), default=None),
    }
    down = {top: {}}
    for n in reversed(order):
        if n in leaves or n == root:
            continue
        degree = len(children[n]) + 1
        exterior = down.pop(n)
        votes = collect([exterior] + [up[c] for c in children[n]], ref)
        internal = [c for c in children[n] if c not in leaves]
        if internal:
            ordinary = {
                s: m
                for s, v in votes.items()
                if (m := response(shift(v, ref[s]))) != ref[s]
            }
            for child in internal:
                side = ordinary.copy()
                for s, mask in up[child].items():
                    actual = response(shift(votes[s], mask))
                    if actual == ref[s]:
                        side.pop(s, None)
                    else:
                        side[s] = actual
                down[child] = side
        yield n, votes, degree, exterior, metrics


def encode(obj):
    return json.dumps(obj, separators=(",", ":"), sort_keys=True)


def audit(name, out, trace_root):
    base = trace_root / ("hamming-native" if name == "hamming" else f"chart/{name}")
    source = base / "source.pb"
    trace = base / "trace.jsonl"
    header, *rows = map(json.loads, trace.read_text().splitlines())
    check(
        header["settled"] and not header["dropped"] and not header["evicted"], "history"
    )
    check(header["schema"] == "larch3-physical-trace-v1", "schema")
    chart = next(r for r in rows if r["id"] == header["witness_trace"])
    check(chart["kind"] == "chart", "no chart")
    universe, keys = {}, {}
    options, arcs, _ = decode(
        {"path": str(source), "sha256": header["source_sha256"]},
        universe,
        keys,
        source=True,
    )
    ref = universe["reference"]
    labels = {n: dict(k[2]) for k, n in keys.items()}
    leaves = {n: labels[n] for k, n in keys.items() if k[0] == "leaf"}
    partition = {n: k[1] for k, n in keys.items() if k[0] == "inner"}
    (root,) = (n for k, n in keys.items() if k[0] == "root")
    classes = defaultdict(list)
    for n, part in partition.items():
        classes[part].append(n)
    edges = physical_edges(source)
    check(len(edges) == header["edges"] == len(arcs), "edge mismatch")
    verify_chart(chart, universe, keys, options, edges)
    support = defaultdict(set)
    observed = {}
    final = stars(chart, edges, options, root, leaves.keys())
    provenance = {"source": header["source_sha256"], "trace": sha(trace)}
    cached = None
    if name == "hamming":
        receipt = read(trace_root / "hamming.json")
        check(header["unknown_dags"] == 1 and len(rows) == 1, "hamming history")
        check(
            provenance["source"] == receipt["source"]["sha256"]
            and provenance["trace"] == receipt["native_trace"]["trace_sha256"],
            "changed union",
        )
        for i, pin in enumerate(receipt["inputs"]):
            local, _, _ = decode(pin, universe, keys, source=False, tree=False)
            for n, (inc, choices) in final.items():
                if n not in local:
                    continue
                parents, groups = local[n]
                children = {edges[e][2] for e in choices}
                if edges[inc][0] in parents and all(
                    len(g & children) == 1 for g in groups
                ):
                    support[n, (inc, choices)].add(i)
        provenance["component_chart"] = receipt["cap_to_total_and_used_switches"]
    else:
        replay = trace_root / "replay" / name
        history, *donors = map(
            json.loads, (replay / "trace.jsonl").read_text().splitlines()
        )
        provenance["replay"] = sha(replay / "trace.jsonl")
        check(
            history["source_sha256"]
            == provenance["source"]
            == sha(replay / "source.pb"),
            "source",
        )
        cached = history["witness_trace"]
        pins = read(base / "pins.json")["inputs"]
        check(
            not header["unknown_dags"]
            and not history["dropped"]
            and not history["evicted"]
            and len(rows) == len(donors) + 1 == len(pins) + 1,
            "incomplete donors",
        )
        for row, other, pin in zip(rows[:-1], donors, pins, strict=True):
            check(
                row["stars"] == other["stars"] and row["id"] == other["id"],
                "changed donor",
            )
            chosen = stars(row, edges, options, root, leaves.keys())
            observed[row["id"]] = chosen
            _, wanted, _ = decode(pin, universe, keys, source=False)
            check(
                wanted == {(n, edges[e][2]) for n, (_, t) in chosen.items() for e in t},
                "donor",
            )
            for n, pair in chosen.items():
                support[n, pair].add(row["id"])
    repeated = group_sites(leaves, ref)
    varied = {}
    all_labels = {}
    for n in partition:
        hist = variation(labels[n], repeated, ref)
        if hist:
            all_labels[n] = hist
            varied[n] = sum(sum(b > 0 for b in h) > 1 for h in hist.values())
    (out / f"{name}-hist.json").write_text(encode(all_labels) + "\n")
    results = []
    histories = defaultdict(list)
    with gzip.open(out / f"{name}-stars.jsonl.gz", "wt") as events:
        for row in rows:
            selected = final if row is chart else observed[row["id"]]
            colors = {n: support[n, pair] for n, pair in selected.items() if n != root}
            counts = Counter()
            null = Fraction()
            for n, votes, degree, exterior, metrics in messages(
                selected, edges, root, leaves, labels, ref, colors
            ):
                detail = []
                cost = excess(votes, degree, labels[n], ref, detail)
                peers = classes[partition[n]]
                alternatives = [
                    excess(votes, degree, labels[p], ref) if p != n else cost
                    for p in peers
                ]
                null += Fraction(sum(alternatives), len(peers))
                bad = sum(d > 0 for _, _, _, d in detail)
                tied = sum(m.bit_count() > 1 for _, _, m, _ in detail)
                counts.update(
                    nodes=1,
                    eligible=len(peers) > 1,
                    penalty=cost,
                    positive_nodes=cost > 0,
                    positive_cells=bad,
                    tied=tied,
                    absent=not colors[n],
                    unsupported_penalty=cost if not colors[n] else 0,
                    eligible_penalty=cost if len(peers) > 1 else 0,
                    repeated_variation=varied.get(n, 0),
                    better=min(alternatives) < cost,
                    worse=max(alternatives) > cost,
                )
                if row is not chart:
                    histories[n].append((selected[n], votes, degree, exterior, cost))
                events.write(
                    encode(
                        {
                            "trace": row["id"],
                            "node": n,
                            "incoming": selected[n][0],
                            "choices": selected[n][1],
                            "support": sorted(colors[n]),
                            "excess": cost,
                            "peers": list(zip(peers, alternatives, strict=True)),
                            "exceptions": sorted(detail),
                        }
                    )
                    + "\n"
                )
            if row["score_basis"] == "literal_endpoints":
                check(
                    metrics["literal"] == row["TOTAL"]
                    and metrics["literal_ua"] == row["actual_UA"],
                    "literal",
                )
            if row is chart:
                check(metrics["free"] == row["TOTAL"], "free")
            check(metrics["literal"] >= metrics["free"], "assignment")
            results.append(
                dict(
                    id=row["id"],
                    kind=row["kind"],
                    cached=row["id"] == cached,
                    generation=row["origin_generation"],
                    **metrics,
                    **counts,
                    label_null=float(null),
                    label_null_exact=str(null),
                )
            )
    context = Counter()
    null, fresh = Fraction(), Fraction()
    for n, visits in histories.items():
        size = len(visits)
        if size < 2:
            continue
        context.update(nodes=1, visits=size)
        for (_, choices), votes, degree, old, cost in visits:
            context.update(penalty=cost)
            for (incoming, _), _, _, new, _ in visits:
                price = replace_exterior(votes, degree, labels[n], old, new, ref, cost)
                check(price >= 0, "negative forced cost")
                null += Fraction(price, size)
                fresh += Fraction(not support[n, (incoming, choices)], size)
                context.update(pairs=1, changed=price != cost)
    result = {
        "dataset": name,
        "provenance": provenance,
        "records": results,
        "sites": len(ref),
        "nodes": len(partition),
        "patterns_repeated": len({v[0] for v in repeated.values()}),
        "variable_hist": sum(varied.values()),
        "variable_nodes": sum(x > 0 for x in varied.values()),
        "exchangeable": sum(len(c) > 1 for c in classes.values()),
        "context": dict(**context, expected=float(null), expected_unseen=float(fresh)),
    }
    (out / f"{name}.json").write_text(json.dumps(result, indent=2) + "\n")
    print(name, results[-1], result["context"], flush=True)


def control():
    """Exhaust every internal assignment on repeated sites and two exteriors."""
    # UA -> ( (A,C), (x,x) ). Shift x between A and C to displace the
    # ambiguous left cherry, while giving it different stored bases on
    # the two otherwise identical columns.
    edges = {i: (i // 2, 0 if i == 1 else i % 2, i) for i in range(1, 8)}
    selected = {0: (None, (1,)), 1: (1, (2, 3)), 2: (2, (4, 5)), 3: (3, (6, 7))}
    ref = bytes([1, 1])
    tests = []
    for changed in (False, True):
        state = {0: 2, 1: 2} if changed else {}
        leaves = {4: {}, 5: {0: 2, 1: 2}, 6: state, 7: state}
        labels = {0: {}, 1: {}, 2: {1: 2}, 3: {}, **leaves}
        repeated = group_sites(leaves, ref)
        check(
            variation(labels[2], repeated, ref) == {0: [1, 1, 0, 0]}, "lost variation"
        )
        records = list(
            messages(
                selected, edges, 0, leaves, labels, ref, {n: {1} for n in selected}
            )
        )
        for n, v, d, ext, metrics in records:
            cases = []
            for assignment in itertools.product(BITS, repeat=3):
                word = [1, *assignment, 1, 2, 2 if changed else 1, 2 if changed else 1]
                cases.append(
                    (sum(word[i] != word[i // 2] for i in range(1, 8)), word[n])
                )
            free = min(cases)[0]
            check(metrics["free"] == 2 * free, "free control")
            for b in BITS:
                forced = min(c for c, m in cases if m == b)
                probe = {} if b == 1 else {0: b, 1: b}
                check(excess(v, d, probe, ref) == 2 * (forced - free), "forced control")
            if n == 2:
                tests.append((v, d, ext, excess(v, d, labels[n], ref)))
    (v, d, old, cost), (_, _, new, expected) = tests
    check(
        replace_exterior(v, d, labels[2], old, new, ref, cost) == expected,
        "context control",
    )


def one_switch(path, trace):
    """All single-edge colorings of the specified physical tree."""
    with gzip.open(path, "rt") as lines:
        rows = {r["node"]: r for r in map(json.loads, lines) if r["trace"] == trace}
    parents = {edge: n for n, r in rows.items() for edge in r["choices"]}
    result = []
    for node, row in rows.items():
        incoming = row["incoming"]
        if incoming not in parents:
            continue
        inside = {node}
        while True:
            old = len(inside)
            inside.update(
                n for n, r in rows.items() if parents.get(r["incoming"]) in inside
            )
            if old == len(inside):
                break
        inner = set.intersection(*(set(rows[n]["support"]) for n in inside))
        outer = set.intersection(
            *(set(rows[n]["support"]) for n in rows.keys() - inside)
        )
        for a, b in itertools.product(sorted(outer), sorted(inner)):
            if a != b:
                result.append([incoming, parents[incoming], node, a, b, len(inside)])
    return sorted(result)


def summarize(folder):
    cases = [read(folder / "panel" / f"d{i}.json") for i in range(1, 11)]
    donors = [r for c in cases for r in c["records"][:-1]]
    cached = [r for r in donors if r["cached"]]
    chart = [c["records"][-1] for c in cases]
    check(len(cached) == 10 and len(donors) == 98, "missing donor")
    check(
        all(a["literal"] == b["free"] for a, b in zip(cached, chart, strict=True)),
        "tie",
    )

    def totals(rows):
        keys = (
            "nodes",
            "penalty",
            "positive_nodes",
            "positive_cells",
            "tied",
            "absent",
            "unsupported_penalty",
            "eligible",
            "eligible_penalty",
            "better",
            "worse",
            "repeated_variation",
        )
        return {k: sum(r[k] for r in rows) for k in keys} | {
            "label_null": float(sum(Fraction(r["label_null_exact"]) for r in rows)),
            "literal_gap": sum(r["literal"] - r["free"] for r in rows),
            "positive_trees": sum(r["literal"] > r["free"] for r in rows),
        }

    return {
        "donors": totals(donors),
        "cached": totals(cached),
        "chart": totals(chart),
        "contexts": {
            k: sum(c["context"].get(k, 0) for c in cases)
            for k in sorted(set().union(*(c["context"] for c in cases)))
        },
        "single_switch": {
            c["dataset"]: one_switch(
                folder / "panel" / (c["dataset"] + "-stars.jsonl.gz"),
                c["records"][-1]["id"],
            )
            for c in cases
            if c["records"][-1]["switches"] == 1
        },
        "variable_hist": sum(c["variable_hist"] for c in cases),
        "variable_nodes": sum(c["variable_nodes"] for c in cases),
        "hamming": totals(read(folder / "union/hamming.json")["records"]),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--summary", action="store_true")
    parser.add_argument("--traces", type=Path, default=TRACES)
    parser.add_argument(
        "--cases", default=",".join([f"d{i}" for i in range(1, 11)] + ["hamming"])
    )
    args = parser.parse_args()
    control()
    if args.summary:
        print(json.dumps(summarize(args.out), indent=2))
        return
    args.out.mkdir()
    for case in args.cases.split(","):
        audit(case, args.out, args.traces.resolve())


if __name__ == "__main__":
    main()
