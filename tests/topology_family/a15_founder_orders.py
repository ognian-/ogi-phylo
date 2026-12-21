"""Meter ordered named SPR menus, including future opportunities.

python3 -B tests/topology_family/a15_founder_orders.py RESULTS_ROOT WORK [--jobs N]
Each pair row carries all continuation scores in action-ID order, including
an explicit mark for an exhausted or illegal action. Stopping is action -1.
"""

import csv
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from multiprocessing import Pool
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nni, nodes, parse, proper, table, tags


def numbers(values):
    return ",".join(map(str, sorted(values))) or "-"


def ties(prices):
    best = min(prices.values())
    return best, numbers(i for i, v in prices.items() if v == best)


def changed(t, base):
    current = {x.mask: x for x in nodes(t) if x.left}
    profiles = {c for c, x in current.items() if c in base and x.profile != base[c].profile}
    splits = {c for c, x in current.items() if c not in base or x.rule != base[c].rule}
    return current, profiles, splits


def menu(e, tree, rng):
    """Price all rooted NNIs. Enrich for nearby ties and include latent contacts.

    No perturbation edge, inverse or later score is available to this routine.
    A latent action needs an absent clade and comes from exposing a new edge
    in a selected one-move tree. Only the name, never its future price, is used.
    """
    scans = []
    for act, _, p in nni(tree):
        t = e.move(tree, act)
        scans.append((e.score(t), act, p, t))
    check(len(scans) == 2 * (e.n - 2), "incomplete NNI scan")
    rng.shuffle(scans)
    scans.sort(key=lambda x: x[0])
    score = e.score(tree)
    strict = [rec for rec in scans if rec[0] < score][:6]
    seeds = [p for _, _, p, _ in strict] or [next(p for v, _, p, _ in scans if v == score)]

    def proximity(p):
        return min((p ^ q).bit_count() if q & p else e.n + p.bit_count() for q in seeds)

    neutral = [rec for rec in scans if rec[0] == score]
    worse = [rec for rec in scans if rec[0] > score]
    local = sorted(neutral, key=lambda x: proximity(x[2]))[:6]
    broad = [x for x in neutral if x not in local][:4]
    # At local minima keep additional costly continuations.
    paid = sorted(worse, key=lambda x: (proximity(x[2]), x[0]))[:18 - len(strict + local + broad)]
    active = strict + local + broad + paid
    check(len(active) == 18, "insufficient local contacts")
    # Randomized ID tie-breaking independent of first price.
    rng.shuffle(active)
    latent = {}
    for _, (a, d), _, t in active:
        candidates = [(u, p) for u, _, p in nni(t) if (a | d) in u]
        if candidates:
            act, p = rng.choice(candidates)
            latent.setdefault(act, (None, act, p, None))
    check(len(latent) >= 4, "insufficient latent contacts")
    return active + list(latent.values())[:6], scans


def evaluate(e, row, out):
    name, ident, group = (row[k] for k in ("lineage", "start", "group"))
    e.work.clear()
    seed = int.from_bytes(sha256(ident.encode()).digest()[:8], "little")
    clades = parse(row["clades"])
    tree = e.read(clades)
    score = e.score(tree)
    check(int(row["score"]) == score and row["key"] == tree.key.hex(), "start mismatch")
    base = {x.mask: x for x in nodes(tree) if x.left}
    edits, scans = menu(e, tree, Random(seed))
    inputs = []
    orders = []
    witness = defaultdict(set)
    first = {-1: score}
    endpoint = {}
    prefix = [name, ident, group, score]
    chosen = {a: i for i, (_, a, _, _) in enumerate(edits)}
    nni_rows = [[chosen.get(act, ""), f"{act[0]:x}", f"{act[1]:x}", f"{p:x}", v]
                for v, act, p, _ in scans]
    table(out / "menus" / f"{ident}.tsv", "id cut graft parent score", nni_rows)
    for i, (v, act, p, t) in enumerate(edits):
        if not t:
            check(e.move(tree, act) is None, "latent move already legal")
            inputs.append(prefix + [i, *[f"{a:x}" for a in (*act, p)], "", "", "", "", "", "", ""])
            continue
        cur, profile, splits = changed(t, base)
        box, eight = e.labels(cur.keys())
        inputs.append(prefix + [i, *[f"{a:x}" for a in (*act, p)], v, box, eight, tags(profile),
                                tags(splits), t.key.hex(), len(clades - cur.keys())])
        best = v
        winner = t
        for j, (u, other, q, _) in enumerate(edits):
            if i == j:
                continue
            head = prefix + [i, j, *[f"{a:x}" for a in (*act, *other)], v, u]
            start = e.work.copy()
            pair = e.move(t, other)
            if pair is None:
                orders.append(head + [None] * 13 + [1, 1, 0, 0])
                continue
            pair_price = e.score(pair)
            current, profiles, new = changed(pair, base)
            b, k = e.labels(current.keys())
            values = {-1: pair_price}
            last = pair
            for z, (_, tail, _, _) in enumerate(edits):
                if z == i or z == j:
                    continue
                moved = e.move(pair, tail)
                if moved is not None:
                    value = e.score(moved)
                    if value < min(values.values()):
                        last = moved
                    values[z] = value
            optimum, actions = ties(values)
            if optimum < best:
                best = optimum
                winner = last
            delta = e.work - start
            continuation = ",".join(str(values.get(z, "-")) for z in range(len(edits)))
            orders.append(head + [pair_price, optimum, b, k, pair.key.hex(), tags(profiles), tags(new),
                                  tags(clades - current.keys()), tags(current.keys() - base.keys()),
                                  actions, continuation, last.key.hex(), int(p & q == 0),
                                  delta["probe"], delta["illegal"], delta["join"], delta["reference"]])
        first[i] = best
        endpoint[i] = winner
    optimum, actions = ties(first)
    for i, v in first.items():
        witness[v].add(proper(endpoint[i]) if i != -1 else clades)
    tied = []
    for i, v in sorted(first.items()):
        t = tree if i == -1 else endpoint[i]
        tied.append([ident, i, v, int(v == optimum), *e.labels(proper(t)), t.key.hex(), tags(proper(t))])
    # Independent conditional-cost replay, including every tied first action,
    # grouped by exact named topology. The complete pair table retains all ties.
    e.verify(witness)
    costs = [e.work[k] for k in ("probe", "illegal", "join", "reference", "verified")]
    summary = prefix + [row["radius"], row["rep"], row["distance"], seed, len(edits),
                        scans[0][0], optimum, actions, *costs]
    return inputs, orders, tied, [summary]


def worker(args):
    source, out, rows = args
    e = Experiment(source)
    parts = [evaluate(e, row, out) for row in rows]
    print(rows[0]["lineage"], len(parts), flush=True)
    return parts


def main(source, out, jobs):
    groups = defaultdict(list)
    with (out / "starts.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            groups[row["lineage"]].append(row)
    (out / "menus").mkdir(exist_ok=True)
    with Pool(jobs) as pool:
        results = pool.map(worker, [(source, out, rows) for rows in groups.values()])
    common = "lineage start group score "
    headings = [common + "id cut graft parent value box eight profiles splits key displaced",
                common + "a b cut_a graft_a cut_b graft_b after_a after_b after_ab best_ab box eight key "
                "profiles splits removed added ties prices winner disjoint probes illegal joins reference",
                "start a best optimal box eight key clades",
                common + "radius rep distance seed menu direct best ties probes illegal joins reference verified"]
    for i, (file, head) in enumerate(zip(["actions", "orders", "tied", "search"], headings, strict=True)):
        rows = [r for parts in results for panel in parts for r in panel[i]]
        check(all(len(x) == len(head.split()) for x in rows), f"width {file}")
        table(out / f"{file}.tsv", head, rows)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--jobs", type=int, default=3)
    args = p.parse_args()
    main(args.source, args.out, args.jobs)
