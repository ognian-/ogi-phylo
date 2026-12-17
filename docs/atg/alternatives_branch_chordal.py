"""Finite witness for the complete multipartite incidence family of d10."""

import argparse
import json
from collections import defaultdict
from itertools import product
from pathlib import Path

import incidence
from construct_records import encode, require, sha

# Coordinates in the zero-based, sites-first v6 column order. Each pair
# of labels belongs to a single structural block. Observations include UA.
SITES = 667
ARMS = ((685, 788), (806, 840))
CENTER = (899, 910)
DROP = ((899,), (910,), *tuple(product(*ARMS)))


def observations(folder):
    source = folder / "source.pb"
    prior = folder / "prior.txt"
    h, rows = incidence.receipt(prior.read_text())
    graph = incidence.native(source)
    raw = incidence.parse_tree(graph)[0]
    incidence.check_identity(h, raw, graph.reference, graph.reference_id)
    obs = [dict(v) for _, v in sorted(raw.items())] + [{}]
    require(h["sites"] == SITES and len(obs) == 298, "d10 observations")
    sites = defaultdict(list)
    for t in rows["topology_certify_structural_site"]:
        sites[t["block"]].append(t["site"])
    require(
        len({s for block in sites.values() for s in block})
        == sum(map(len, sites.values())),
        "overlapping blocks",
    )
    owners = []
    tips = [[] for _ in obs]
    for b, item in enumerate(rows["topology_certify_structural_block"]):
        require(item["ordinal"] == b, "block order")
        ids = {}
        for i, record in enumerate(obs):
            key = tuple(record.get(s, 0) for s in sites[b])
            label = ids.setdefault(key, len(owners) + SITES + len(ids))
            tips[i].append(label)
        require(len(ids) == item["distinct"], "block cardinality")
        owners.extend([b] * len(ids))
    require(len(owners) == 774 and len(tips[0]) == 189, "d10 structural dimension")
    owner = {j + SITES: b for j, b in enumerate(owners)}
    return (
        {"source": sha(source.read_bytes()), "prior": sha(prior.read_bytes())},
        owner,
        tips,
    )


def graph(owner, tips, dropped=()):
    live = sorted(set(owner) - set(dropped))
    adj = {j: 0 for j in live}
    for tip in tips:
        seen = [j for j in tip if j in adj]
        mask = sum(1 << j for j in seen)
        for j in seen:
            adj[j] |= mask ^ (1 << j)
    return adj


def bits(mask):
    while mask:
        q = mask & -mask
        yield q.bit_length() - 1
        mask ^= q


def order(owner, tips, dropped=()):
    """Greedy fill restricted to distinct owner colors. Failure is inconclusive."""
    adj = graph(owner, tips, dropped)
    groups = defaultdict(int)
    for j in adj:
        groups[owner[j]] |= 1 << j
    out = []
    while adj:
        best = None
        for j, m in adj.items():
            if m.bit_count() >= len(groups):
                continue
            if any((m & g).bit_count() > 1 for g in groups.values()):
                continue
            missing = sum((m & ~adj[k]).bit_count() - 1 for k in bits(m))
            if best is None or missing < best[0]:
                best = (missing, j)
            if not missing:
                break
        require(best is not None, "no legal greedy vertex")
        _, j = best
        out.append(j)
        m = adj.pop(j)
        for k in bits(m):
            adj[k] = (adj[k] | m) & ~((1 << j) | (1 << k))
    return out


def verify_order(owner, tips, dropped, sequence):
    """Independent set-based replay. Each later neighborhood becomes a clique."""
    adj = {i: set() for i in owner if i not in dropped}
    for tip in tips:
        selected = set(tip).intersection(adj)
        require(
            len({owner[j] for j in selected}) == len(selected), "ambiguous observation"
        )
        for j in selected:
            adj[j].update(selected - {j})
    added = 0
    for j in sequence:
        require(j in adj, "bad elimination order")
        neighbors = adj.pop(j)
        require(len({owner[k] for k in neighbors}) == len(neighbors), "same-color fill")
        for k in neighbors:
            require(owner[k] != owner[j], "intra-block edge")
            adj[k].remove(j)
            missing = neighbors - {k} - adj[k]
            added += len(missing)
            adj[k].update(missing)
    require(not adj and added % 2 == 0, "incomplete elimination")
    return added // 2


def refine(owner, tips):
    # The label 910 has precisely two observations. Separating them costs
    # one new one-hot row, so undoing this operation loses at most one rank.
    require([i for i, t in enumerate(tips) if 910 in t] == [25, 288], "split premise")
    fresh = max(owner) + 1
    labels = {**owner, fresh: owner[910]}
    lifted = [list(tip) for tip in tips]
    lifted[25][owner[910]] = fresh
    return labels, lifted


def certificate(owner, tips):
    split, refined = refine(owner, tips)
    return {
        "split": order(split, refined),
        "delete": [order(owner, tips, c) for c in DROP],
    }


def verify(owner, tips, orders):
    """A rank-one upper via the split. Six deletion tests localize its support."""
    for b, pair in enumerate((*ARMS, CENTER)):
        require({owner[i] for i in pair} == {b}, "arm numbering")
    for b, arm in enumerate(ARMS):
        corners = set(product(arm, CENTER))
        require(corners <= {(t[b], t[2]) for t in tips}, "missing rectangle")
    split, refined = refine(owner, tips)
    filled = [verify_order(split, refined, (), orders["split"])]
    for cut, seq in zip(DROP, orders["delete"], strict=True):
        filled.append(verify_order(owner, tips, cut, seq))
    return filled


def run(folder, out, check=False):
    meta, owner, tips = observations(folder)
    if check:
        record = json.loads(out.read_bytes())
        require(record["hashes"] == meta, "foreign premises")
        orders = record["orders"]
    else:
        orders = certificate(owner, tips)
    result = verify(owner, tips, orders)
    print("fills", result, flush=True)
    if not check:
        out.write_bytes(encode({"hashes": meta, "orders": orders, "fill": result}))
    else:
        require(result == record["fill"], "fill report")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    run(**vars(cli.parse_args()))
