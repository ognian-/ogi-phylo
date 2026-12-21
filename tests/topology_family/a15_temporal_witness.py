"""Audit warm trajectory controls and one-contact Hamming exchanges. Offline.

python3 -B tests/topology_family/a15_temporal_witness.py RESULTS_ROOT OUT
"""
import argparse
import csv
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from campaign import table
from independent import replay
from optimal import check


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def hamming_graph(obs):
    """Index edits relative to the reference, including alternate-to-alternate."""
    words = sorted(set(obs.values()))
    ids = {w: i for i, w in enumerate(words)}
    edges = [set() for _ in words]
    for i, word in enumerate(words):
        for k, (site, base) in enumerate(word):
            check(base in (1, 2, 4, 8), "ambiguous observation")
            for letter in (0, 1, 2, 4, 8):
                if letter >= base:
                    continue
                new = word[:k] + (((site, letter),) if letter else ()) + word[k+1:]
                j = ids.get(new)
                if j is not None:
                    edges[i].add(j)
                    edges[j].add(i)
    return ids, edges


def connected(nodes, edges):
    """Independent cycle rank for connected induced graph, -1 if disconnected."""
    todo = [min(nodes)]
    seen = set(todo)
    twice = 0
    for v in todo:
        hood = edges[v] & nodes
        twice += len(hood)
        todo.extend(hood - seen)
        seen.update(hood)
    return twice // 2 + 1 - len(nodes) if seen == nodes else -1


def distance(x, y):
    return sum(x.get(k) != y.get(k) for k in x.keys() | y.keys())


def audit(path, pin, point, previous, identity):
    """Each candidate has one contact to the stored parent in this witness."""
    check(sha256(path.read_bytes()).hexdigest() == pin, "foreign literal")
    g = replay.native(path)
    obs, children, root, score, ua = replay.parse_tree(g, literal=True)
    check(score == point, f"price mismatch {path} {score} {point}")
    if not identity:
        ids, edges = hamming_graph(obs)
        identity.extend([g.reference, g.reference_id, obs, ids, edges, [dict(w) for w in sorted(ids)]])
    ref, rid, expected, ids, edges, words = identity
    check((g.reference, g.reference_id, obs) == (ref, rid, expected), "changed observations")
    ranks = {name: i for i, name in enumerate(sorted(obs))}
    edits = {v: dict(changes) for _, _, v, changes in g.edges}
    order, parent, state, paid = [root], {}, {root: {}}, {root: 0}
    for v in order:
        for w in children[v]:
            order.append(w)
            parent[w] = v
            x = state[w] = state[v].copy()
            for site, b in edits[w].items():
                check(b in (1, 2, 4, 8), "ambiguous internal assignment")
                if b == 1 << b"ACGT".index(ref[site - 1]):
                    x.pop(site, None)
                else:
                    x[site] = b
            paid[w] = distance(state[v], x)
    check(sum(paid.values()) == score, "wrong assignment bill")
    sites = {}
    totals = Counter()
    clades, marked = set(), set()
    for v in reversed(order[1:]):
        if not children[v]:
            name = g.names[v]
            sites[v] = 1 << ranks[name], {ids[obs[name]]}
            continue
        paid[v] += sum(paid[w] for w in children[v])
        entries = [sites.pop(w) for w in children[v]]
        mask = sum(row[0] for row in entries)
        n = mask.bit_count()
        if n < len(obs):
            clades.add(mask)
        tips = set.union(*(row[1] for row in entries)) if n <= 32 else set()
        sites[v] = mask, tips
        if len(tips) < 3:
            continue
        totals["cuts"] += 1
        cycles = connected(tips, edges)
        if cycles < 0:
            continue
        totals["connected"] += 1
        charge = min(distance(state[parent[v]], words[i]) for i in tips)
        saving = paid[v] - (len(tips) - 1 + charge)
        check(saving >= 0, "paid assignment beats exact contact minimum")
        totals["strict"] += saving > 0
        totals["best"] = max(totals["best"], saving)
        totals["nonzero"] += charge > 0
        if cycles:
            marked.add(mask)
            totals["cycles"] += cycles
    old, active = previous
    delta = [len(clades - old), len(old - clades), len(marked & active)]
    return ([point, ua, len(obs), len(words), sum(map(len, edges)) // 2,
             len(clades), totals["cuts"], totals["connected"], totals["nonzero"],
             totals["strict"], totals["best"], len(marked), totals["cycles"], *delta], (clades, marked))


def panels(source):
    t = source / "atg-turns.jvVVmx1v/signal"
    steps = {(r["case"], r["mode"], r["turn"]): r for r in rows(t / "steps.tsv")}
    bills = {(r["case"], r["mode"]): r for r in rows(t / "outcomes.tsv")}
    for case in ("d1", "d3", "d4"):
        identity = []
        seen = {}
        for mode in ("merged", "alternate", "race", "gain", "0100", "0111"):
            base = t / "live" / case / mode / "run"
            bill = bills[case, mode]
            previous = set(), set()
            start = int(bill["admission"])
            for i in range(5):
                if i:
                    row = steps[case, mode, str(i)]
                    path = base / f"search-{i-1:06d}/witness.pb"
                    check(row["cursor"] == bill["path"][i-1] and int(row["global_before"]) == start,
                          "wrong path")
                    pin, start, work = row["literal"], int(row["global_after"]), int(row["work"])
                else:
                    path = base / "grammar-000002/witness.pb"
                    pin, work = sha256(path.read_bytes()).hexdigest(), "-"
                if pin not in seen:
                    values, snapshot = audit(path, pin, start, previous, identity)
                    seen[pin] = values[:-3], snapshot
                else:
                    check(sha256(path.read_bytes()).hexdigest() == pin, "changed cached tree")
                measures, snapshot = seen[pin]
                check(measures[0] == start, "forecast charged as observed")
                delta = [len(snapshot[0] - previous[0]), len(previous[0] - snapshot[0]),
                         len(snapshot[1] & previous[1])] if i else ["-"] * 3
                yield [case, mode, i, work, *measures, *delta, pin]
                previous = snapshot
            check(start == int(bill["score"]) and work == int(bill["work"]), "wrong final clock")
    r = source / "larch3-r19.FpyeaYQr"
    identity = []
    for mode, init, inp, out, score, work in [
            ("dc", r / "comparison/continue-dc/run/witness.pb",
             "ccb3e418e36e1438c2699b699da14064645b5b7f1461b4d099ac24c7ac1093dd",
             "ab32b316008935fb5cc6fb7057aa4dabee867b94e0efcc4e1be11bf108dcc9b0", 59421, 25826686635),
            ("old", source / "native-plateau-port.V9eldLOr/startmat-serial-native/witness.pb",
             "cdc6962a7349cd1c9f4b0526f2a1f6d576da46133533c318bc1477b43fe73366",
             "e98e152735517cb7d57af1cd96c631388374938e31e93f0aa9b7ef54f3ba583b", 59420, 26348688106)]:
        previous = set(), set()
        for i, (path, pin, point) in enumerate([(init, inp, 59422), (r / f"graft/{mode}/witness.pb", out, score)]):
            measures, previous = audit(path, pin, point, previous, identity)
            yield ["Startmat", mode, i, work if i else "-", *measures[:-3],
                   *(measures[-3:] if i else ["-"] * 3), pin]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    tiny = {i: x for i, x in enumerate([(), ((7, 2),), ((7, 4),), ((7, 4), (9, 8)), ((8, 1), (12, 4))])}
    ids, edges = hamming_graph(tiny)
    check(connected({ids[w] for w in list(tiny.values())[:4]}, edges) == 1 and
          connected(set(ids.values()), edges) == -1, "wrong exchange graph")
    table(args.out / "temporal-witness.tsv",
          "case mode step cumulative_work score ua tips words edges clades cuts connected nonzero strict "
          "max_gain cyclic cycle_rank gained lost cyclic_retained sha256", panels(args.source))


if __name__ == "__main__":
    main()
