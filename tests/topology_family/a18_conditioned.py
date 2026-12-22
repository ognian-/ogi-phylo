"""Reopen protected d10 grammars using legal SPRs, with and without exterior steering."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nodes, proper, table, tags
from a17_conditioned import add_contacts
from a18_condition_contacts import Scanner, read_cases, realize


def literal(tree):
    return {t.rule for t in nodes(tree) if t.left}


def chart(e, merge, splits, fixed, width, contextual):
    # A proxy for each productive span. Use the protected witness wherever possible.
    locked = {t.mask: t for t in nodes(fixed) if t.left}
    proxy = {m: (0, t.profile) for m, t in e.tips.items()}
    rules = defaultdict(list)
    work = Counter()

    def combine(x, y):
        p, d = merge(x[1], y[1])
        return x[0]+y[0]+d, p

    for m, a, b in sorted(splits):
        if a not in proxy or b not in proxy:
            continue
        rules[m].append((a, b))
        if m in locked:
            proxy[m] = locked[m].cost, locked[m].profile
        else:
            t = combine(proxy[a], proxy[b])
            work['proxy'] += 1
            if m not in proxy or t < proxy[m]:
                proxy[m] = t

    # Each context is a literal legal outside tree. The first optimizes against
    # a proxy child, the other follows the protected derivation if available.
    ref = e.fitch.leaves[0]
    outer = {e.full: (0, 0, ref)}
    protect = {e.full: (0, ref)}
    for m in reversed(rules):
        if m not in outer:
            continue
        for a, b in rules[m]:
            for c, s in ((a, b), (b, a)):
                if c not in rules:
                    continue
                cost, p = combine(outer[m][1:], proxy[s])
                rank = (cost+merge(p, proxy[c][1])[1], cost, p)
                work['outer'] += 2
                if c not in outer or rank < outer[c]:
                    outer[c] = rank
                if m in locked and a == locked[m].left.mask and b == locked[m].right.mask:
                    protect[c] = combine(protect[m], proxy[s])
                    work['outer'] += 1

    # Keep one cheapest derivation per root mask vector. Equal costs prefer
    # novel splits for plateau exploration. Enforce the protected response.
    states = {m: [(0, 0, t.profile, m, None, None)] for m, t in e.tips.items()}
    known = literal(fixed)
    for m in rules:
        if m not in outer:
            continue
        rows = {}
        for a, b in rules[m]:
            work['pairs'] += len(states[a])*len(states[b])
            diff = int((m, a, b) not in known)
            for x in states[a]:
                for y in states[b]:
                    p, change = merge(x[2], y[2])
                    cost, novelty = x[0]+y[0]+change, x[1]+y[1]-diff
                    if p not in rows or (cost, novelty) < rows[p][:2]:
                        rows[p] = (cost, novelty, p, m, x, y)
        if m == e.full:
            break
        if m in locked:
            forced = rows[locked[m].profile]
            check(forced[0] <= locked[m].cost, "incumbent response lost")
        keep = list(rows.values())
        if len(keep) > width:
            work['overflow'] += 1
            contexts = [outer[m][1:]]
            if m in protect and protect[m] != contexts[0]:
                contexts.append(protect[m])
            work['response'] += len(contexts)*len(keep)

            def estimated(v):
                return v[0]+min(z+merge(v[2], q)[1] for z, q in contexts), *v[:3]

            local = sorted(keep, key=lambda v: v[:3])[:width]
            outside = sorted(keep, key=estimated)[:width]
            work['swaps'] += len({v[2] for v in outside}-{v[2] for v in local})
            keep = outside if contextual else local
            if m in locked and all(v[2] != forced[2] for v in keep):
                work['forced'] += 1
                keep[-1] = forced
        states[m] = keep
    best = min(rows.values(), key=lambda v: (v[0]+merge(v[2], ref)[1], v[1], v[2]))

    def build(v):
        return e.join(build(v[4]), build(v[5])) if v[4] else e.tips[v[3]]

    winner = build(best)
    check(winner.cost == best[0] and winner.profile == best[2] and e.score(winner) <= e.score(fixed),
          "lost protected chart witness")
    return winner, work


def select(actions, before, seed, active):
    # Give a strict best move priority, then prefer unseen named graft clades.
    rng = Random(seed)
    strict, equal, rise = [], [], []
    for x in actions:
        (strict if x[0] < before else equal if x[0] == before else rise).append(x)
    rng.shuffle(strict)
    strict.sort(key=lambda t: t[0])
    rng.shuffle(equal)
    rng.shuffle(rise)
    seen = {m for m, _, _ in active}
    selected = strict[:1]
    for cap, candidates in ((4, strict[1:]), (8, equal), (12, rise)):
        for action in candidates:
            if len(selected) >= cap:
                break
            c = action[1] | action[2]
            if c not in seen:
                selected.append(action)
                seen.add(c)
    return selected, len(strict)


def run(root, out, width, waves):
    e = Experiment(root)
    scan = Scanner(out/"contacts.so", e)
    merge = lru_cache(maxsize=120000)(e.fitch.join)
    trajectory, trees, edits = [], [], []
    for i, row, req, ban, pool in read_cases(e, out):
        base = set().union(*(literal(t) for t in pool))
        for arm in ("local", "context"):
            tree = pool[0]
            active = set(base)
            for step in range(1, waves+1):
                before = e.score(tree)
                extra = add_contacts(base if step == 1 else literal(tree), req)
                active.update((m, a, b) for m, a, b in extra if m not in ban and a not in ban and b not in ban)
                actions, legal, work = scan.scan(tree, req, ban, before+1)
                chosen, strict = select(actions, before, 180000+64*i+step, active)
                contacts = [realize(e, tree, action, req, ban) for action in chosen]
                for t, (price, a, b) in zip(contacts, chosen, strict=True):
                    edits.append((i, arm, step, price, hex(a), hex(b), t.key.hex()))
                    active.update(literal(t))
                fixed = min([tree, *contacts], key=e.score)
                tree, counters = chart(e, merge, active, fixed, width, arm == "context")
                score = e.score(tree)
                rights = proper(tree)
                check(req <= rights and not rights & ban, "wrong target")
                record = (i, arm, step, before, e.score(fixed), score, legal, work, strict,
                          len(chosen), len(active), *(counters[c] for c in "pairs proxy outer response overflow swaps forced".split()))
                trajectory.append(record)
                trees.append((i, arm, step, score, tree.key.hex(), tags(rights)))
                print(*record, flush=True)
        table(out/"trajectory.tsv", "case arm step before direct score legal joins strict chosen rules "
              "pairs proxy outer response overflow swaps forced", trajectory)
        table(out/"trajectory-trees.tsv", "case arm step score key clades", trees)
        table(out/"trajectory-edits.tsv", "case arm step score cut graft key", edits)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--width", type=int, default=4)
    cli.add_argument("--waves", type=int, default=4)
    args = cli.parse_args()
    run(args.source, args.out, args.width, args.waves)
