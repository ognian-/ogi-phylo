"""An exploratory four-step d10 walk from the signed projections.

Offer legal SPR moves to a versioned grammar. A sampled winner of the fully
repriced grammar becomes the physical donor for the next step. Fractional
slacks and integer suggestions are proposal priorities only.
"""
import argparse
from collections import Counter
import heapq
from pathlib import Path

from a15_founder import Experiment, nodes, parse, proper, tags
from a19_repack_rows import Bank, parse_terms
from campaign import table
from optimal import check
from t18_policy import price
from t19_replan import literal_tree
from t24_predict import distribution
from u29_exchange import rows, residual


def pressure(e, b, t, x, arm):
    # The R21 capacity ledger charges every physical copy, including tied
    # patterns. Restore physical site IDs before forming the priority mask.
    err = residual(e, t, b, x)
    excess = {i: err[z]+x[z] for i, z in b.owner.items()}
    active = Counter()
    for _, row, rhs, weight, _ in b.proof.paid:
        slack = sum(excess.get(i, 0)*a for i, a in row.items())-rhs
        check(slack >= 0, "negative fractional slack")
        for i, a in row.items():
            active[i] += weight*slack*a
    if arm == "packing":
        high = {i for i in active if active[i] and excess.get(i, 0)}
    elif arm == "integer":
        high = {i for i, j in b.owner.items() if err[j] > 0}
    else:
        high = set()
    return sum(1 << (4*(len(e.columns)-i)) for i in high), len(high)


def offers(e, t, need, flags, meter):
    # Both ends must have the same least strict required ancestor.
    groups, siblings, parts = {}, {}, {}
    for p in nodes(t):
        if p.left:
            for a, b in ((p.left, p.right), (p.right, p.left)):
                groups[a.mask] = p.mask if p.mask in need or p == t else groups[p.mask]
                siblings[a.mask], parts[a.mask] = b, a

    def charge(a, b):
        meter["profiles"] += 1
        z = e.fitch.empty(a.profile & b.profile)
        return z.bit_count()+2*(z & flags).bit_count()

    cuts = [(charge(v, siblings[m]), m) for m, v in parts.items()]
    # Each active cut offers its three cheapest destinations, then fill
    # the 96 proposal slots across distinct cuts before a second use.
    stream = []
    for fee, m in sorted(cuts, key=lambda a: (-a[0], a[1])):
        a = parts[m]
        legal = ((charge(a, u), g) for g, u in parts.items() if groups[m] == groups[g]
                 and not m & g and u != siblings[m])
        for j, (cost, graft) in enumerate(heapq.nsmallest(3, legal)):
            stream.append((j, cost-fee, m, graft))
        if len(stream) >= 288:
            break
    return [(cut, graft) for _, _, cut, graft in sorted(stream)[:96]]


def walk(e, b, source, arm, log, donors):
    rank, bank = int(source["rank"]), source["bank"]
    t = e.read(parse(source["clades"]))
    x = Counter(parse_terms(source["point"]))
    need, ban = parse(source["need"]), parse(source["ban"])
    menu = literal_tree(t)
    previous = e.score(t), 1
    e.work.clear()
    for epoch in range(1, 5):
        meter = Counter()
        mask, hot = pressure(e, b, t, x, arm)
        pool = {}
        probes = offers(e, t, need, mask, meter)
        for move in probes:
            alt = e.move(t, move)
            if alt is None:
                continue
            clades = proper(alt)
            if not (need <= clades and not clades & ban):
                continue
            pool[alt.key] = e.score(alt), alt.key, alt
        check(len(probes) == 96 and pool, "depleted physical menu")
        add = heapq.nsmallest(4, pool.values())
        best = min(previous[0], add[0][0])
        before = len(menu)
        for cost, _, z in add:
            menu |= literal_tree(z)
        v, n, build, tariff = distribution(e, menu)
        check(v <= best and (v < previous[0] or n >= previous[1]), "grammar regression")
        t = build((epoch-1) % n)
        clades = proper(t)
        check(need <= clades and not clades & ban and e.score(t) == v, "illegal winner")
        log.append((rank, bank, arm, epoch, hot, len(probes), len(pool), meter["profiles"],
                    e.work["join"], len(menu)-before, len(menu), tariff, previous[0], best, v, n,
                    t.key.hex()))
        previous = v, n
        e.work.clear()
    check(price(e, menu)[:2] == previous, "different independent recount")
    donors.append((rank, bank, arm, t.key.hex(), tags(proper(t))))
    print(rank, bank, arm, *previous, flush=True)


def run(w, data, src):
    w.mkdir()
    e, b = Experiment(data), Bank(data)
    check(e.columns == b.proof.cols, "rank changes")
    log, donors = [], []
    for r in rows(src / "witnesses.tsv"):
        if r["arm"] == "signed":
            for arm in ("distance", "packing", "integer"):
                walk(e, b, r, arm, log, donors)
    table(w/"u29-feedback.tsv", "rank bank arm epoch hot probes legal profiles joins new rules chart_work "
          "start direct score winners key", log)
    table(w/"donors.tsv", "rank bank arm key clades", donors)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("source", type=Path)
    a = p.parse_args()
    run(a.out, a.data, a.source)
