"""Reconstruct the A19.1 residual domains from literal observations.

Bridge checks use edge-incidence parity in a BFS tree. A second spanning
tree oracle deletes edges from connected subsets. The small residual scorer
optimizes ancestral states with four-state Sankoff on every original site.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from fractions import Fraction
from functools import lru_cache
from itertools import combinations, product
from pathlib import Path
import re

from a19_chai import PILOT, check, digest, inputs, read, result, table
from independent import hierarchy, replay


def parse_newick(path, names):
    text = path.read_text().strip()
    tokens = re.findall(r"t[0-9]+|[(),;]", text)
    check("".join(tokens) == text, "unexpected Newick tokens")
    by_name = {v: 1 << i for i, v in enumerate(names)}
    stack, clades = [], set()
    for token in tokens:
        if token.startswith("t"):
            stack.append(by_name[token])
        if token == ")":
            x, y = stack.pop(), stack.pop()
            check(not x & y, "repeated named leaf")
            stack.append(x | y)
            clades.add(x | y)
    check(stack == [(1 << len(names))-1] and len(clades) == len(names)-1, "wrong Newick tree")
    return clades - set(stack)


def tree(path):
    graph = replay.native(path)
    obs, children, ua, cost, _ = replay.parse_tree(graph, literal=True)
    identity = replay.bound["reference_and_observations_pin"](obs, graph.reference, graph.reference_id)
    names = [name.decode() for name in sorted(obs)]
    ranks = {name: 1 << i for i, name in enumerate(sorted(obs))}
    root, = children[ua]
    order = [root]
    for v in order:
        order.extend(children[v])
    seq = []
    for name in sorted(obs):
        row = bytearray(graph.reference)
        for i, base in obs[name]:
            row[i-1] = b"ACGT"[base.bit_length()-1]
        seq.append(row.decode())
    spans = {}
    for v in reversed(order):
        if children[v]:
            a, b = children[v]
            check(not spans[a] & spans[b], "overlapping descendants")
            spans[v] = spans[a] | spans[b]
        else:
            spans[v] = ranks[graph.names[v]]
    full = (1 << len(seq))-1
    check(spans[root] == full, "missing names")
    clades = frozenset(spans.values()) - set(ranks.values()) - {full}
    return tuple(names), tuple(seq), graph.reference.decode(), identity, cost, clades


def matrix_trees(vs, edges):
    index = {x: j for j, x in enumerate(vs)}
    lap = [[Fraction(0)]*len(vs) for _ in vs]
    for a, b in edges:
        x, y = index[a], index[b]
        lap[x][x] += 1
        lap[y][y] += 1
        lap[x][y] -= 1
        lap[y][x] -= 1
    det = Fraction(1)
    for i in range(len(vs)-1):
        det *= lap[i][i]
        for j in range(i+1, len(vs)-1):
            t = lap[j][i] / lap[i][i]
            for k in range(i+1, len(vs)-1):
                lap[j][k] -= t*lap[i][k]
    check(det.denominator == 1, "nonintegral Kirchhoff count")
    return int(det)


def masks(edges, labels, root, n):
    """XOR incidence in a BFS tree. One crossing edge means a bridge."""
    adjacency = defaultdict(list)
    for i, (x, y) in enumerate(edges):
        adjacency[x].append((y, 1 << i))
        adjacency[y].append((x, 1 << i))
    order, parent, boundary = [root], {root: root}, {}
    for x in order:
        boundary[x] = 0
        for y, bit in adjacency[x]:
            boundary[x] |= bit
            if y not in parent:
                parent[y] = x
                order.append(y)
    if len(order) != len(labels):
        return None
    values = labels.copy()
    result = set()
    for x in reversed(order[1:]):
        if boundary[x].bit_count() == 1 and 1 < values[x].bit_count() < n:
            result.add(values[x])
        boundary[parent[x]] ^= boundary[x]
        values[parent[x]] |= values[x]
    check(boundary[root] == 0 and values[root] == (1 << n)-1, "unclosed projection")
    return frozenset(result)


@lru_cache(maxsize=512)
def projection(sequences, ref, subset):
    keep = [i for i in range(len(ref)) if subset & (1 << i)]
    labels = defaultdict(int)
    columns = [set() for _ in keep]
    for i, row in enumerate((*sequences, ref)):
        x = tuple(row[j] for j in keep)
        for c, base in zip(columns, x, strict=True):
            c.add(base)
        labels[x] |= 1 << i if i < len(sequences) else 0
    root = tuple(ref[j] for j in keep)
    edges = []
    for x in labels:
        for i, alphabet in enumerate(columns):
            for base in alphabet:
                if x[i] >= base:
                    continue
                y = x[:i] + (base,) + x[i+1:]
                if y in labels:
                    edges.append((x, y))
    cuts = masks(edges, labels, root, len(sequences))
    check(cuts is not None, "disconnected tight graph")
    count, options = "-", []
    if len(labels) <= 16:
        count = matrix_trees(list(labels), edges)
        if count <= 1024:
            for candidate in combinations(edges, len(labels)-1):
                choice = masks(candidate, labels, root, len(sequences))
                if choice is not None:
                    options.append(choice)
            check(len(options) == count, "incomplete option list")
    return len(labels), cuts, str(count), options


def compatible(x, y):
    return not any((a & b) not in (0, a, b) for a in x for b in y)


def closure(families, required, pairs):
    live = {k: set(v) for k, v in families.items() if v}
    forced = set(required)
    while True:
        old = (len(forced), sum(map(len, live.values())))
        for k, offers in live.items():
            kept = {o for o in offers if compatible(o, forced)}
            if pairs:
                kept = {o for o in kept if all(j == k or any(compatible(o, q) for q in v)
                                               for j, v in live.items())}
            check(kept, "no surviving option")
            live[k] = kept
            forced.update(frozenset.intersection(*kept))
        if old == (len(forced), sum(map(len, live.values()))):
            return live, forced


def resolutions(parts):
    """All refinements at one junction by bipartitions with a fixed pivot."""
    if len(parts) == 1:
        yield frozenset()
        return
    for m in range(1, (1 << len(parts))-1, 2):
        a = [v for j, v in enumerate(parts) if m & (1 << j)]
        b = [v for j, v in enumerate(parts) if not m & (1 << j)]
        for x, y in product(resolutions(a), resolutions(b)):
            yield x | y | {sum(parts)}


def refinements(n, cuts):
    full = (1 << n)-1
    parts = hierarchy(n, sorted(cuts | {full}))
    open_nodes = [children for children in parts.values() if len(children) > 2]
    for add in product(*(resolutions(c) for c in open_nodes)):
        yield frozenset(cuts).union(*add) - {full}


@lru_cache(maxsize=64)
def score(sequences, ref, cuts):
    n = len(sequences)
    full = (1 << n)-1
    frontier = {1 << i: 1 << i for i in range(n)}
    rules = []
    for m in sorted(cuts | {full}):
        bit = m & -m
        a = frontier.pop(bit)
        b = m ^ a
        check(frontier.pop(b & -b) == b and not a & b, "invalid named clades")
        frontier[bit] = m
        rules.append((m, a, b))
    check(frontier == {1: full}, "incomplete tree")
    result = 0
    for col in zip(*sequences, ref, strict=True):
        states = {1 << j: [int(x != base) for base in "ACGT"] for j, x in enumerate(col[:-1])}
        for m, a, b in rules:
            costs = [v+w for v, w in zip(states.pop(a), states.pop(b), strict=True)]
            cap = min(costs)+1
            states[m] = [min(v, cap) for v in costs]
        result += states[full]["ACGT".index(col[-1])]
    return result


def decode(value):
    return frozenset() if value == "-" else frozenset(int(x, 16) for x in value.split(","))


def audit(observations, folder, requested=None):
    names, seq, ref, identity, _, _ = observations
    n = len(seq)
    meta = result(folder)
    check((meta["reference_sha256"], meta["observations_sha256"]) == identity and tuple(meta["mask_order"]) == names,
          "changed rank order or observations")
    check(meta["schema"] == "larch3.equal-partitions.v1" and meta["complete"] and meta["global_coverage"] and
          meta["scope"] == "named_rooted_binary" and meta["scoring"] == "unit_free_internal_fixed_reference_ua",
          "wrong scope")
    floor = meta["lower_bound"]
    check(floor == meta["minimum_changes"], "unmatched floor")
    offers, rows = read(folder/"partitions.tsv"), read(folder/"projections.tsv")
    check(len(rows) == 2*len(offers) == 2*meta["partitions"] and offers, "missing partition")
    if requested:
        check([int(v["left_hex"], 16) for v in offers] == requested, "changed supplied masks")
    families, bridges, observed = {}, set(), {}
    for i, row in enumerate(offers):
        a, b = int(row["left_hex"], 16), int(row["right_hex"], 16)
        check(a and b and not a & b and a | b == (1 << len(ref))-1, "overlap or omission")
        found, value = set(), 0
        for j, m in enumerate((a, b)):
            block = i*2+j
            vertices, cuts, trees, options = projection(seq, ref, m)
            claimed = rows[block]
            check([int(claimed[k]) for k in ("block", "vertices", "bridges", "enumerated")] ==
                  [block, vertices, len(cuts), len(options)] and claimed["tree_count"] == trees, "projection receipt")
            check(vertices == int(row["left_distinct" if j == 0 else "right_distinct"]), "distinct count")
            families[block] = options
            found.update(cuts)
            observed[block] = cuts
            value += vertices-1
        check([int(row[k]) for k in ("id", "lower", "clades", "gain", "cumulative")] ==
              [i, floor, len(found), len(found-bridges), len(found | bridges)] and value == floor,
              "wrong cumulative offer")
        bridges.update(found)
    short = read(folder/"partition-core.tsv")
    check(len(short) == meta["core_partitions"] and short, "empty core")
    unique = {int(r["left_hex"], 16): observed[2*i] | observed[2*i+1] for i, r in enumerate(offers)}
    retained = [unique[int(r["left_hex"], 16)] for r in short]
    check(set.union(set(), *retained) == bridges, "uncovered bridge")
    if meta["minimum_bridge_cover"] and len(short) > 1:
        check(all(set.union(set(), *group) != bridges for group in combinations(unique.values(), len(short)-1)),
              "nonminimum bridge cover")
    cuts = read(folder/"bridges.tsv")
    initial = {int(r["mask"], 16) for r in cuts if int(r["round"]) == 0}
    check(initial == bridges and len(initial) == meta["bridge_clades"], "wrong bridge union")
    for r in cuts:
        if int(r["round"]) == 0:
            check(int(r["mask"], 16) in observed[int(r["block"])], "invented bridge")
    live, forced = closure(families, bridges, meta["pair_filter"])
    check(len(forced) == len(cuts) == meta["forced_clades"] and
          forced == {int(r["mask"], 16) for r in cuts}, "unexpected extra clade")
    claimed, kept = defaultdict(list), defaultdict(list)
    for row in read(folder/"options.tsv"):
        k = int(row["block"])
        check(k in families and int(row["option"]) == len(claimed[k]), "stale option")
        choice = decode(row["clades"])
        claimed[k].append(choice)
        if int(row["live"]):
            kept[k].append(choice)
    for k, options in families.items():
        check(Counter(options) == Counter(claimed[k]), "different spanning options")
        if options:
            expected = [v for v in options if v in live[k]]
            check(Counter(expected) == Counter(kept[k]) and len(expected) == int(rows[k]["live"]),
                  "unsound option removal")
    actual = [int(r["score"]) for r in read(folder/"resolutions.tsv")]
    check(meta["scored_domain"] == "bridges" and meta["physical_witness"], "expected tiny explicit chart")
    prices = {t: score(seq, ref, t) for t in refinements(n, bridges)}
    winners = {t for t, value in prices.items() if value == floor}
    check(sorted(actual) == sorted(prices.values()) and min(actual) == floor and
          len(actual) == int(meta["bridge_resolutions"]) == meta["scored"], "named residual disagreement")
    check(all(forced <= t for t in winners) and len(winners) == int(meta["represented_trees"]),
          "lost optimal refinement")
    physical = tree(folder/"sample.pb")
    check(physical[:4] == observations[:4] and physical[4] == floor and physical[5] in winners,
          "sample is outside the optimal family")
    return sorted(actual), winners


def run(scope, out):
    pilot = {(r["sample"], int(r["seed"])): r for r in read(PILOT)}
    receipts, cores = [], []
    for p in range(2, 12):
        sample = f"p{p}"
        folder = scope/"chai"/sample
        source = folder/"founder.pb"
        obs = tree(source)
        lines = (folder/"clean.fasta").read_text().splitlines()
        expected = sorted(zip((q[1:] for q in lines[::2]), lines[1::2], strict=True))
        check(list(zip(*obs[:2], strict=True)) == expected and obs[2] == (folder/"ua.txt").read_text().strip(),
              "changed Chai observations")
        tasks = list(inputs(scope/"chai", p, pilot))
        all_winners = []
        for arm, seed, selected in tasks:
            path = out/arm/sample
            report = result(path)
            check(report["seed"] == seed and report["source_sha256"] == digest(source) and
                  report["supplied"] == bool(selected), "wrong input")
            if selected:
                check(report["partitions_sha256"] == digest(out/"requests"/f"{sample}.{arm}.tsv"), "foreign masks")
            prices, winners = audit(obs, path, selected)
            check(len(winners) == 1 and min(prices) == 2*len(expected)-3, "unexpected optimum")
            short = out/"core"/arm/sample
            reduced = read(path/"partition-core.tsv")
            short_price, short_winners = audit(obs, short, [int(r["left_hex"], 16) for r in reduced])
            check(result(short)["partitions_sha256"] == digest(path/"partition-core.tsv") and
                  short_price == prices and short_winners == winners, "reduced core disagreement")
            cores.append((arm, sample, ",".join(r["left_hex"] for r in reduced), digest(path/"partition-core.tsv")))
            all_winners.extend(winners)
            if p < 4:
                ordinary = result(out/"ordinary"/sample)
                check((ordinary["minimum_changes"], ordinary["represented_trees"]) ==
                      (min(prices), str(len(winners))), "ordinary oracle mismatch")
            receipts.append((arm, sample, ",".join(map(str, prices)), len(winners), digest(path/"sample.pb")))
            print(*receipts[-1], flush=True)
        recovered = parse_newick(folder/"recovered.nwk", obs[0])
        check(all(t == recovered for t in all_winners), "held-out rooting disagreement")
        full = (1 << len(expected))-1
        def unrooted(tree):
            return {min(x, full ^ x) for x in tree if x.bit_count() < len(expected)-1}
        check(unrooted(recovered) == unrooted(parse_newick(folder/"planted.nwk", obs[0])), "held-out split mismatch")
    table(out/"chai-masks.tsv", "arm sample left_masks core_sha256", cores)
    table(out/"chai-witnesses.tsv", "arm sample scores winners sample_sha256", receipts)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("scope", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.scope, args.out)
