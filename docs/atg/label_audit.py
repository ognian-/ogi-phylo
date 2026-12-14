"""Count local physical edge combinations in the archived d1–d10 adaptive panel."""

import hashlib
import itertools
import json
import math
import sys
from collections import Counter, defaultdict
from graphlib import TopologicalSorter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from larch3_shared.geometry import _ALLELE, _fields, _mutation
from sparse_replay import join, pattern_weights

ARCHIVE = ROOT.parent / "ogi-phylo-results"
SUITE = ARCHIVE / "same-tree-drift-qualification.lvUGGl18" / "suite-v2"


def check(ok, message):
    if not ok:
        raise ValueError(message)


def decode(pin, universe, keys, *, source, tree=True):
    """Match one pinned full input to the final physical graph on exact keys."""
    path = ARCHIVE / pin["path"].split("/ogi-phylo-results/")[1]
    data = path.read_bytes()
    check(hashlib.sha256(data).hexdigest() == pin["sha256"], "changed input")
    names = {}
    children = defaultdict(lambda: defaultdict(list))
    writes = defaultdict(list)
    parents = defaultdict(set)
    topo = TopologicalSorter()
    ref = None
    for tag, wire, payload in _fields(data):
        if wire != 2:
            continue
        if tag == 4:
            ref = bytes(_ALLELE[c] for c in payload)
        elif tag == 2:
            node = list(_fields(payload))
            labels = [v for k, w, v in node if k == 2 and w == 2]
            if labels:
                (name,) = labels
                names[next((v for k, _, v in node if k == 1), 0)] = name
        elif tag == 1:
            edge = list(_fields(payload))
            ids = {k: v for k, w, v in edge if w == 0}
            parent, group, child = (ids.get(k, 0) for k in (2, 3, 4))
            topo.add(parent, child)
            children[parent][group].append(child)
            check(parent not in parents[child], "parallel edge")
            parents[child].add(parent)
            changes = dict(_mutation(v) for k, w, v in edge if k == 5 and w == 2)
            check(
                all(m.bit_count() == 1 for m in changes.values()),
                "ambiguous stored genome",
            )
            writes[parent].append((child, changes))
    nodes = tuple(topo.static_order())
    root = nodes[-1]
    check(
        set(nodes) - parents.keys() == {root} and len(children[root]) == 1, "invalid UA"
    )
    check(set(names) == set(nodes) - children.keys(), "unexpected terminal")
    check(len(names) == len(set(names.values())), "repeated sample")
    ranks = {name: i for i, name in enumerate(sorted(names.values()))}
    if source:
        universe.update(names=ranks, reference=ref)
    check(
        ranks == universe["names"] and ref == universe["reference"], "domain mismatch"
    )
    if not source and tree:
        check(all(len(p) == 1 for p in parents.values()), "donor has multiple parents")
        check(
            all(len(g) == 1 for row in children.values() for g in row.values()),
            "donor is a DAG",
        )

    states = {root: {}}
    for parent in reversed(nodes):
        for child, updates in writes[parent]:
            row = states[parent].copy()
            for site, mask in updates.items():
                if mask == ref[site]:
                    row.pop(site, None)
                else:
                    row[site] = mask
            check(states.setdefault(child, row) == row, "inconsistent incoming labels")
    canon, cover = {}, {}
    partitions = Counter()
    for node in nodes:
        genome = tuple(sorted(states[node].items()))
        if node in names:
            cover[node] = 1 << ranks[names[node]]
            key = ("leaf", cover[node], genome)
        else:
            parts = []
            union = 0
            for group in children[node].values():
                (part,) = {cover[c] for c in group}
                check(not (union & part), "overlapping slots")
                union |= part
                parts.append(part)
            cover[node] = union
            partition = tuple(sorted(parts))
            key = ("root" if node == root else "inner", partition, genome)
            if node != root:
                partitions[partition] += 1
        if source:
            check(key not in keys, "duplicate canonical node")
            keys[key] = node
        canon[node] = keys[key]
    check(cover[root] == (1 << len(names)) - 1, "incomplete cover")
    arcs = {(canon[p], canon[c]) for c, row in parents.items() for p in row}
    options = {
        canon[node]: (
            {canon[p] for p in parents[node]},
            [{canon[c] for c in g} for g in children[node].values()],
        )
        for node in children
        if node != root
    }
    return options, arcs, partitions


def solve(universe, keys, options, arcs, support, mode):
    """Minimize TOTAL. Track tie extremes of unsupported stars or support switches."""
    ref = universe["reference"]
    states = {node: dict(k[2]) for k, node in keys.items() if k[0] == "leaf"}
    weights = pattern_weights(states, ref)
    (root,) = (v for k, v in keys.items() if k[0] == "root")
    order = TopologicalSorter()
    for p, c in arcs:
        order.add(p, c)
    table = {}
    leaves = {
        n: {tuple((s, m) for s, m in sorted(d.items()) if s in weights): (0, 0, 0)}
        for n, d in states.items()
    }

    def rows(n, p, source):
        if n in leaves:
            return leaves[n].items()
        return table[n, p, source].items()

    def retain(out, profile, cost, low, high):
        old = out.get(profile)
        if old is None or old[0] > cost:
            out[profile] = (cost, low, high)
        elif old[0] == cost:
            out[profile] = (cost, min(low, old[1]), max(high, old[2]))

    finals = []
    for n in order.static_order():
        if n in leaves or n == root:
            continue
        incoming, groups = options[n]
        offered = support[n]
        # At a node, each incoming edge and local outgoing tuple is supported
        # by a set of input IDs. For the switch test, send separate rows to
        # each possible color of the parent. This avoids products of colors.
        allowed = defaultdict(set)
        if mode == "switch":
            for (p, _), colors in offered.items():
                allowed[p].update(colors)
        else:
            for p in incoming:
                allowed[p].add(None)
        for p in incoming:
            for color in allowed[p]:
                table[n, p, color] = {}
        if mode == "full":
            tuples = itertools.product(*groups)
        else:
            tuples = {t for _, t in offered}
        for t in tuples:
            t = tuple(sorted(t))
            targets = defaultdict(list)
            for p in incoming:
                colors = offered.get((p, t))
                if mode == "switch":
                    for child_color in colors or ():
                        for parent_color in allowed[p]:
                            targets[child_color].append(
                                (
                                    table[n, p, parent_color],
                                    int(parent_color != child_color),
                                )
                            )
                elif mode != "joint" or colors:
                    targets[None].append((table[n, p, None], int(not colors)))
            for color, destinations in targets.items():
                for sel in itertools.product(*(rows(c, n, color) for c in t)):
                    profile, score, *_ = join([(m, c[0]) for m, c in sel], ref, weights)
                    a = sum(c[1] for _, c in sel)
                    b = sum(c[2] for _, c in sel)
                    for out, extra in destinations:
                        retain(out, profile, score, a + extra, b + extra)
        if root in incoming:
            for color in allowed[root]:
                finals.extend(
                    (score + sum(weights[s] for s, m in mask if not m & ref[s]), lo, hi)
                    for mask, (score, lo, hi) in rows(n, root, color)
                )
    best = min(finals)[0]
    return (
        best,
        min(l for s, l, h in finals if s == best),
        max(h for s, l, h in finals if s == best),
    )


def price(universe, keys, options, arcs, support, expected, *, switch=False):
    args = universe, keys, options, arcs, support
    full, low, high = solve(*args, "full")
    out = solve(*args, "out")[0]
    joint, changes, _ = solve(*args, "switch" if switch else "joint")
    check(expected == full <= out <= joint, "inconsistent restricted scores")
    check((low == 0) == (full == joint), "inconsistent contact minimum")
    return full, out, joint, low, high, changes if switch else "-"


def hamming():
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
    return price(
        universe,
        keys,
        options,
        arcs,
        support,
        receipt["native_chart"]["chart_score"],
        switch=True,
    )


def audit(dataset):
    folder = SUITE / dataset / "larch"
    events = [
        json.loads(line)
        for line in (folder / "run/LEDGER.jsonl").read_text().splitlines()
    ]
    check(events[0]["event"] == "initial", "no founder")
    accepted = [
        r["result"] for r in events if r["event"] == "offer-result" and r["accepted"]
    ]
    pins = [events[0]["source"]]
    previous = pins[0]
    for step in accepted:
        check(step["previous_source"] == previous, "broken generation chain")
        for selected in step["selected"]:
            check(selected["verified"], "unverified donor")
            pins.append(selected["witness"])
        previous = step["source"]
    target = json.loads((folder / "cold/PLAN.json").read_text())["source"]
    check(target == previous, "ledger does not end at chart input")
    check(len({pin["sha256"] for pin in pins}) == len(pins), "duplicate input")

    universe, keys = {}, {}
    options, arcs, partitions = decode(target, universe, keys, source=True)
    seen = defaultdict(lambda: defaultdict(set))
    all_arcs = set()
    for index, pin in enumerate(pins):
        local, edges, _ = decode(pin, universe, keys, source=False)
        all_arcs.update(edges)
        for node, (incoming, groups) in local.items():
            (parent,) = incoming
            choice = tuple(sorted(next(iter(g)) for g in groups))
            seen[node][parent, choice].add(index)
    check(
        options.keys() == seen.keys() and arcs == all_arcs,
        "unexplained physical inventory",
    )

    stats = Counter(
        trees=len(pins),
        internal=len(options),
        edges=len(arcs),
        multigenome_partitions=sum(n > 1 for n in partitions.values()),
        multigenome_nodes=sum(n for n in partitions.values() if n > 1),
    )
    for node, (incoming, groups) in options.items():
        legal = math.prod(map(len, groups))
        observed = seen[node]
        choices = {t for _, t in observed}
        for parent, choice in observed:
            check(
                parent in incoming
                and len(choice) == len(groups)
                and all(len(g.intersection(choice)) == 1 for g in groups),
                "invalid tuple",
            )
        if legal == 1:
            check(len(observed) == len(incoming), "unexplained incoming edge")
            stats["incoming_only" if len(incoming) > 1 else "single"] += 1
            continue
        stats["multi"] += 1
        stats["out_legal"] += legal
        stats["out_seen"] += len(choices)
        stats["out_gaps"] += legal > len(choices)
        stats["joint_legal"] += len(incoming) * legal
        stats["joint_seen"] += len(observed)
        stats["joint_gaps"] += len(incoming) * legal > len(observed)
        stats["new_context"] += len(incoming) * len(choices) - len(observed)
    chart = json.loads((folder / "cold/RESULT.json").read_text())["chart"]
    return stats, price(universe, keys, options, arcs, seen, chart["chart_score"])


if __name__ == "__main__":
    columns = [
        "trees",
        "internal",
        "edges",
        "multigenome_partitions",
        "multigenome_nodes",
        "single",
        "incoming_only",
        "multi",
        "out_legal",
        "out_seen",
        "out_gaps",
        "joint_legal",
        "joint_seen",
        "joint_gaps",
        "new_context",
    ]
    print("dataset", *columns, sep="\t")
    total = Counter()
    results = []
    for i in range(1, 11):
        name = f"d{i}"
        row, priced = audit(name)
        results.append((name, *priced))
        total.update(row)
        print(name, *(row[k] for k in columns), sep="\t", flush=True)
    print("all", *(total[k] for k in columns), sep="\t")

    print(
        "dataset",
        "free",
        "out",
        "joint",
        "minimum_absent",
        "maximum_absent",
        "minimum_switch",
        sep="\t",
    )
    for result in results:
        print(*result, sep="\t")
    print("historical-best-graft-source-union", *hamming(), sep="\t")
