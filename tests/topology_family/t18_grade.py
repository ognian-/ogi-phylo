"""Generate future traces only under an intact lock, then grade sealed decisions."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import check, parse, proper, table
from a15_founder_grammar import literal, chart
from a15_temporal import rows
from t17_outcomes import restricted_count
from t17_retention import solve
from t18_lock import lock
from t18_policy import ARMS, BUDGETS, CAP, decode, read_group, usage, viable
from t18_walk import Alignment, CLOCK, HEADER, HORIZONS, PANELS, walk


def continuation(source, out):
    lock(out)
    check(not (out/"future.tsv").exists(), "future already recorded")
    data = defaultdict(list)
    for r in rows(out/"prefix.tsv"):
        data[r["panel"], int(r["group"]), int(r["donor"])].append(r)
    traces = []
    for panel in PANELS:
        e = Alignment(source, panel)
        for group in range(6):
            for donor in range(3):
                prefix = data[panel, group, donor]
                start = e.read(parse(prefix[-1]["clades"]))
                seen = {bytes.fromhex(r["key"]) for r in prefix}
                check(len(seen) == CLOCK+1 and start.key in seen, "wrong branch")
                traces.extend(walk(e, panel, group, donor, start, seen, CLOCK+1, CLOCK+max(HORIZONS)))
    table(out/"future.tsv", HEADER, traces)


def simultaneous(e, menus):
    """Vector of minimum/count semirings on the union of compatible transitions.

    A row belongs only to arms where both child responses and the *same*
    local production are admitted. An alternative that loses in one arm can
    survive in another. Every arm sees the same sequence of response products.
    """
    accept = defaultdict(int)
    for i, menu in enumerate(menus):
        for r in menu:
            accept[r] |= 1 << i
    all_policies = (1 << len(menus))-1
    leaves = {i: (0, 1) for i in range(len(menus))}
    states = {m: {x.profile: [all_policies, leaves]} for m, x in e.tips.items()}
    cost = 0
    arm_costs = [0]*len(menus)
    for r in sorted(accept):
        m, (a, b) = r
        dest = states.setdefault(m, {})
        for p, (left, l) in states[a].items():
            for q, (right, s) in states[b].items():
                permitted = accept[r] & left & right
                if not permitted:
                    continue
                z, delta = e.fitch.join(p, q)
                cost += 1
                check(cost <= CAP, "common product budget")
                cell = dest.setdefault(z, [0, {}])
                cell[0] |= permitted
                while permitted:
                    i = (permitted & -permitted).bit_length()-1
                    permitted &= permitted-1
                    arm_costs[i] += 1
                    x, nl = l[i]
                    y, nr = s[i]
                    v = x+y+delta
                    old = cell[1].get(i)
                    if old is None or v < old[0]:
                        cell[1][i] = v, nl*nr
                    elif v == old[0]:
                        cell[1][i] = v, old[1]+nl*nr
    results = [[] for _ in menus]
    for p, (_, block) in states[e.full].items():
        delta = e.fitch.join(p, e.fitch.leaves[0])[1]
        for i, (v, n) in block.items():
            results[i].append((v+delta, n))
    values = []
    for i, entries in enumerate(results):
        best = min(v for v, _ in entries)
        values.append((best, sum(n for v, n in entries if v == best), arm_costs[i]))
    return cost, values


def inspect(e, menu, verify):
    p = solve(e, menu)
    rules = defaultdict(set)
    for m, children in menu:
        rules[m].add(children)
    value, count, witness, _, joins, _ = chart(e, rules, limit=CAP)
    check((p.price, p.count, p.joins) == (value, count, joins), "chart disagreement")
    verify[value].add(witness)
    return p


def check_trace(e, prefix, future, verify):
    trace = defaultdict(list)
    for r in prefix+future:
        trace[int(r["donor"])].append(r)
    trees = {}
    for donor, seq in sorted(trace.items()):
        prior, seen = None, set()
        check(len(seq) == CLOCK+1+(max(HORIZONS) if donor < 3 else 0), "wrong walk length")
        for t, r in enumerate(seq):
            w = parse(r["clades"])
            price = int(r["score"])
            check(price == int(seq[0]["score"]) and int(r["step"]) == t and w not in seen,
                  "non-neutral or repeated walk")
            if prior is not None:
                # A rooted NNI exchanges exactly one clade for one crossing it.
                old, = prior-w
                new, = w-prior
                check(old & new and old & ~new and new & ~old and
                      old & new == int(r["cut"], 16) and new & ~old == int(r["graft"], 16),
                      "not the claimed NNI")
            seen.add(w)
            prior = w
            verify[price].add(w)
            if t-CLOCK in HORIZONS:
                tree = e.read(w)
                check(tree.key.hex() == r["key"], "trajectory changed")
                trees[t-CLOCK, donor] = frozenset(literal(tree).items())
    return trees


def grade(source, out):
    lock(out)
    plan = rows(out/"choices.tsv")
    choices = {(r["panel"], int(r["group"]), int(r["k"]), r["arm"]): r for r in plan}
    check(len(plan) == len(choices) == len(PANELS)*6*len(BUDGETS)*len(ARMS), "incomplete choices")
    traces = {name: rows(out/f"{name}.tsv") for name in ("prefix", "future")}
    outcomes, audits, edges = [], [], []
    for panel in PANELS:
        e = Alignment(source, panel)
        verify = defaultdict(set)
        for g in range(6):
            def window(name):
                return [r for r in traces[name] if r["panel"] == panel and int(r["group"]) == g]
            pre = window("prefix")
            frames = read_group(e, pre)
            trees = check_trace(e, pre, window("future"), verify)
            old = frozenset.union(*(tree for f in frames for tree in f))
            active = frozenset.union(*frames[-1][:3])
            today = inspect(e, active, verify)
            info = {}
            archived = {}
            for k in BUDGETS:
                for arm in ARMS:
                    r = choices[panel, g, k, arm]
                    payload = bytes.fromhex(r["payload"])
                    archive = decode(e, payload)
                    check(len(archive) == k and len(payload) == int(r["bytes"]) and archive <= old-active,
                          "unavailable storage")
                    observed = inspect(e, viable(e, active | archive), verify)
                    check((observed.price, observed.count) == (int(r["now"]), int(r["now_count"])),
                          "unreproducible paid price")
                    info[k, arm] = (today.price-observed.price, int(observed.count > today.count))
                    archived[k, arm] = archive
            repeated = Counter()
            for h in HORIZONS:
                advancing = frozenset.union(*(trees[h, i] for i in range(3)))
                rights = {(0, "none"): advancing, (0, "full"): advancing | old}
                rights.update({key: viable(e, advancing | menu) for key, menu in archived.items()})
                common, targets = simultaneous(e, list(rights.values()))
                pools = {key: inspect(e, menu, verify) for key, menu in rights.items()}
                check(targets == [(p.price, p.count, p.joins) for p in pools.values()],
                      "shared menu leakage")
                base, oracle = pools[0, "none"], pools[0, "full"]
                same = lambda p, q: p.price == q.price
                for (k, arm), archive in archived.items():
                    key = k, arm
                    p = pools[key]
                    visits, _ = usage(p)
                    used = set(visits) & (archive-advancing)
                    overlap = restricted_count(p, advancing) if same(p, base) else 0
                    check(p.price <= base.price and oracle.price <= p.price and
                          (not same(p, base) or overlap == base.count) and
                          (not same(p, oracle) or p.count == restricted_count(oracle, rights[key])),
                          "broken inclusion")
                    direct = pools[k, "direct"]
                    shared = restricted_count(p, rights[k, "direct"]) if same(p, direct) else 0
                    check(not same(p, direct) or shared == restricted_count(direct, rights[key]),
                          "asymmetric intersection")
                    forecast, broader = info[key]
                    outcomes.append([panel, g, h, k, arm, base.price, base.count, oracle.price,
                                     oracle.count, p.price, p.count, p.count-overlap, p.count-shared,
                                     len(used), sum(visits[x] for x in used),
                                     sum(repeated[key, s] > 0 for s in used), int(forecast > 0),
                                     int(not forecast and broader), p.joins, common])
                    for s in sorted(used):
                        repeated[key, s] += 1
                        edges.append([panel, g, h, k, arm, *map(hex, s[1]), visits[s], p.count])
                audits.append([panel, g, h, common, sum(p.joins for p in pools.values()),
                               len(advancing), len(old), len(oracle.splits-advancing)])
        e.verify(verify)
        print(panel, "independent Sankoff", e.work["verified"], flush=True)
    table(out/"outcomes.tsv", "panel group horizon k arm base original oracle total price count "
          "exclusive outside_direct used occurrences repeated predict_score predict_volume joins common", outcomes)
    table(out/"audits.tsv", "panel group horizon common separate active bank needed", audits)
    table(out/"usage.tsv", "panel group horizon k arm left right uses count", edges)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--continue-only", action="store_true")
    cli.add_argument("--audit-only", action="store_true")
    args = cli.parse_args()
    if not args.audit_only:
        continuation(args.source, args.out)
    if not args.continue_only:
        grade(args.source, args.out)
