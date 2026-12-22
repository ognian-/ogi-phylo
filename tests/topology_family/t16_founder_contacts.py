"""Descriptive donor tests after the forecast lock. No features enter steering.

How local can a successful donor graft be? In the pooled grammar assign a
charge to every split missing from the receiver's named split set. Minimize
first score then the largest altered parent size. The latter is a bottleneck
objective, so retaining one witness gives a minimum but no tie count.
"""

import argparse
from collections import defaultdict
from itertools import combinations, product
from pathlib import Path

from a15_founder import Experiment, check, named, nodes, parse, proper, table, tags
from a15_founder_native import digest, measurements, read
from t16_founder_fit import TRAIN
from t16_founder_predict import check_lock

PUB = Path(__file__).resolve().parents[2] / "publication"


def patch(e, tree, mask, donor):
    check(mask == donor.mask, "wrong replacement address")
    if tree.mask == mask:
        return donor
    if tree.left.mask & mask:
        return e.join(patch(e, tree.left, mask, donor), tree.right)
    return e.join(tree.left, patch(e, tree.right, mask, donor))


def trees(e, blocks):
    if len(blocks) == 1:
        yield blocks[0]
        return
    for extra in range(len(blocks) - 1):
        for members in combinations(blocks[1:], extra):
            left = (blocks[0], *members)
            right = tuple(c for c in blocks if c not in left)
            for x, y in product(trees(e, left), trees(e, right)):
                yield e.join(x, y)


def split(t):
    return min(t.left.mask, t.right.mask)


def minimum(e, receiver, donors):
    home = {p.mask: p.rule for p in nodes(receiver) if p.left}
    pool = defaultdict(set)
    for t in (receiver, *donors):
        for p in nodes(t):
            if p.left:
                pool[p.mask].add(p.rule)
    states = {c: {x.profile: (0, 0, x)} for c, x in e.tips.items()}
    for mask in sorted(pool):
        rows = {}
        for rule in sorted(pool[mask]):
            c, a, b = rule
            check(c == a | b and not a & b and 0 < a < b, "acyclic named split")
            size = 0 if home.get(c) == rule else c.bit_count()
            for (_, left, x), (_, right, y) in product(states[a].values(), states[b].values()):
                w = e.join(x, y)
                proposal = (w.cost, max(size, left, right), w)
                if w.profile not in rows or proposal[:2] < rows[w.profile][:2]:
                    rows[w.profile] = proposal
        states[mask] = rows
    best, cap, witness = min(((e.score(x), radius, x) for _, radius, x in states[e.full].values()),
                             key=lambda r: r[:2])
    changed = [p for p in nodes(witness) if p.left and home.get(p.mask) != p.rule]
    check(cap == max((p.mask.bit_count() for p in changed), default=0), "contact cap mismatch")
    # At the returned minimum there must be a strict price gap below the cap.
    # Replay with an independent scalar profile-price DP, restricting the
    # candidate set before computing any parent states.
    def restricted(limit):
        ledger = {c: {x.profile: 0} for c, x in e.tips.items()}
        for m in sorted(pool):
            out = {}
            for rule in sorted(pool[m]):
                if m.bit_count() > limit and home.get(m) != rule:
                    continue
                _, a, b = rule
                for (u, x), (v, y) in product(ledger[a].items(), ledger[b].items()):
                    p, delta = e.fitch.join(u, v)
                    e.work["cap_check"] += 1
                    out[p] = min(out.get(p, 10**9), x + y + delta)
            ledger[m] = out
        return min(x + e.fitch.join(p, e.fitch.leaves[0])[1] for p, x in ledger[e.full].items())

    below = restricted(cap - 1)
    check(cap > 0 and below > best and restricted(cap) == best, "unverified contact threshold")
    return best, cap, below, len(changed), witness


def audit(source, out, publish):
    check_lock(out)
    e = Experiment(source)
    historical = source / TRAIN
    old = {r["lineage"]: e.read(parse(r["clades"])) for r in read(historical / "starts.tsv")
           if r["radius"] == "anchor"}
    fresh = {r["lineage"]: e.read(parse(r["clades"])) for r in read(out / "starts.tsv")
             if r["radius"] == "anchor"}
    check(len(old) == 7 and len(fresh) == 16 and not old.keys() & fresh.keys(), "wrong anchors")
    named_rights = [x for x in read(PUB / "A15-B15/temporal-rights.tsv") if x["bit"] in ("2", "4")]
    parent, = {int(r["left"], 16) | int(r["right"], 16) for r in named_rights}
    check(parent.bit_count() == 294, "historical address")
    rights = {min(int(r["left"], 16), int(r["right"], 16)): int(r["bit"]) for r in named_rights}
    alternatives = set()
    prior_panel = [r for r in read(PUB / "A15-B15/temporal-contact.tsv")
                   if r["after"] == "629" and r["end_parent"] == "1" and int(r["end_bits"]) & 6 == 0]
    pins = {r["start"]: r["witness"] for r in read(historical / "direct.tsv")}
    check(len(prior_panel) == 14, "missing historical alternatives")
    for r in prior_panel:
        path = historical / "direct" / r["start"] / "witness.pb"
        check(digest(path) == pins[r["start"]], "changed prior witness")
        score, _, present, _ = measurements(path, e.ranks, e.identity, e.columns)
        tree = e.read(frozenset(present - e.tips.keys() - {e.full}))
        alt = split(named(tree, parent))
        check(score == 629 and alt not in rights, "prior split classification")
        alternatives.add(alt)

    samples = defaultdict(set)
    contacts = []
    for name, tree in sorted({**old, **fresh}.items()):
        p = named(tree, parent)
        check(p is not None, "absent historical contact")
        blocks = tuple(b for a in (p.left, p.right) for b in ((a.left, a.right) if a.left else (a,)))
        winners, distinct, values = set(), set(), []
        for candidate in trees(e, blocks):
            result = patch(e, tree, parent, candidate)
            score = e.score(result)
            values.append(score)
            check(result.key not in distinct, "duplicate resolution")
            distinct.add(result.key)
            if score == 629:
                winners.add(split(candidate))
                samples[score].add(proper(result))
        check(min(values) <= e.score(tree) and len(values) in (3, 15), "omitted local resolution")
        contacts.append([name, e.score(tree), f"{split(p):x}", rights.get(split(p), 0),
                         int(split(p) in alternatives), len(values), min(values), values.count(629),
                         len(winners), len(winners & rights.keys()), len(winners & alternatives)])
    table(publish / "t16-founders-contact.tsv", "lineage score split historical prior14 resolutions best "
          "at629 splits629 historical629 prior14_629", contacts)

    acquired = {name: tree for name, tree in fresh.items() if e.score(tree) == 629}
    ledger, witnesses = [], []
    for name, tree in fresh.items():
        initial = e.score(tree)
        if initial == 629:
            continue
        home = {x.mask: x for x in nodes(tree) if x.left}
        for mode, donors in (("prior", old), ("fresh", acquired)):
            successful = []
            for other, donor in donors.items():
                direct = []
                for p in nodes(donor):
                    if p.left and p.mask in home and p.mask != e.full and home[p.mask].key != p.key:
                        candidate = patch(e, tree, p.mask, p)
                        direct.append((e.score(candidate), p.mask.bit_count(), candidate))
                price, size, graft = min(direct, key=lambda x: x[:2])
                best, cap, below, changed, optimum = minimum(e, tree, [donor])
                check(best <= price and (best < price or cap <= size), "lost graft")
                samples[best].add(proper(optimum))
                samples[price].add(proper(graft))
                ledger.append([name, initial, mode, other, price, size, best, cap, below, changed])
                successful.append((price, size))
            price, size = min(successful)
            best, cap, below, changed, optimum = minimum(e, tree, list(donors.values()))
            ledger.append([name, initial, mode, "all", price, size, best, cap, below, changed])
            witnesses.append([name, mode, best, cap, tags(proper(optimum))])
            samples[best].add(proper(optimum))
    e.verify(samples)
    table(publish / "t16-founders-grafts.tsv", "lineage initial donor_pool donor graft size best cap "
          "below_cap changed", ledger)
    table(out / "contact-witnesses.tsv", "lineage pool price cap clades", witnesses)
    table(out / "contact-cost.tsv", "metric count", sorted(e.work.items()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    args.publish.mkdir(exist_ok=True, parents=True)
    audit(args.source, args.out, args.publish)
