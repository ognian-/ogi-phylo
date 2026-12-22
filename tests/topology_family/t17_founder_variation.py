"""Search for 628 through one unobserved clade between observed donor clades.

All controls use exactly the same 36 T17 terminal trees. Only projection
changes. This code is post-lock and does not participate in forecasting.
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

from a15_founder import Experiment, check, nni, parse, table, tags
from a15_founder_expand import extract, price, write_check
from a15_founder_grammar import add, literal
from a15_founder_native import read
from t17_founder_seal import attest


def variation(e, rows):
    """Complete an observed split by intersecting missing span requests.

    For observed disjoint A and B make T=A|B. Accept T when observed
    directly, or if T=P^C for observed P strictly containing observed C.
    A witness for P above T may use different donors for all four spans.
    """
    base, swaps = defaultdict(set), defaultdict(set)
    for r in rows:
        t = e.read(parse(r["clades"]))
        check(e.score(t) == int(r["score"]), "changed donor")
        for p, (a, b) in literal(t).items():
            add(base, p, a, b)
            add(swaps, p, a, b)
        for (u, v), _, p in nni(t):
            add(swaps, u | v, u, v)
            add(swaps, p, u | v, p ^ (u | v))
    masks = set(base) | set(e.tips)
    supply, requests = defaultdict(set), defaultdict(list)
    for p in base:
        for c in masks:
            if c != p and c & p == c:
                requests[p ^ c].append((p, c))
    for a, b in combinations(masks, 2):
        u = a | b
        if not a & b and (u in masks or u in requests):
            add(supply, u, a, b)
    direct, bridge = defaultdict(set), defaultdict(set)
    for u, pairs in supply.items():
        bridge[u].update(pairs)
        if u in masks:
            direct[u].update(pairs)
        for p, c in requests[u]:
            add(bridge, p, u, c)
    check(all(v <= direct[p] for p, v in base.items()), "lost original split")
    check(all(v <= bridge[p] for p, v in swaps.items()), "lost NNI")
    return {"literal": base, "observed": direct, "nni": swaps, "bridge": bridge}


def solve(e, rules, envelope, label, work, sample, out):
    counts = Counter()
    count = sum(map(len, rules.values()))
    print(label, len(rules), count, flush=True)
    best, roots = price(e, rules, counts, 25000000)
    head = [label, len(rules), count, counts["joins"], counts["peak"], counts["dominated"]]
    if best is None:
        work.append(head + [None] * 8)
        return
    active, ids = extract(roots)
    total = sum(r.count for r in roots)
    scopes = {mode: {} for mode in envelope}
    witnesses = {}
    for r in active:
        if not r.splits:
            for d in scopes.values():
                d[r] = 1
            witnesses[r] = 0, ()
            continue
        for mode, d in scopes.items():
            d[r] = sum(d[a] * d[b] for a, b in r.splits
                       if (a.mask, b.mask) in envelope[mode].get(r.mask, ()))
        witnesses[r] = max((witnesses[a][0] + witnesses[b][0] +
                            int((a.mask, b.mask) not in envelope["nni"].get(r.mask, ())),
                            witnesses[a][1] + witnesses[b][1] + (r.mask,)) for a, b in r.splits)
    overlap = {mode: sum(d[r] for r in roots) for mode, d in scopes.items()}
    check(overlap[label] == total, "projection recount")
    novel, tree = max(witnesses[r] for r in roots)
    topo = frozenset(tree[:-1])
    check(e.score(e.read(topo)) == best and len(topo) == e.n - 2, "bad donor witness")
    e.verify({best: [topo]})
    sample.append([label, best, novel, tags(topo)])
    work.append(head + [best, total, len(active), sum(len(x.splits) for x in active),
                        overlap["literal"], overlap["observed"], overlap["nni"], novel])
    if label == "bridge":
        write_check(e, out, "bridge", active, ids, best, total)
        e.export(e.read(topo), out / "bridge.pb")
    print(best, total, counts["joins"], flush=True)


def main(source, out, publish):
    attest(out)
    e = Experiment(source)
    controls = [r for r in read(out / "natural/starts.tsv") if r["radius"] == "terminal"]
    check(len(controls) == 36, "terminal donors")
    envelope = variation(e, controls)
    work, sample = [], []
    for name, rules in envelope.items():
        solve(e, rules, envelope, name, work, sample, out)
    table(publish / "t17-founders-variation.tsv", "panel parents splits joins peak dominated best count "
          "live_states live_rules literal observed nni novel", work)
    table(out / "variation-witness.tsv", "panel best novel clades", sample)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    args.publish.mkdir(exist_ok=True, parents=True)
    main(args.source, args.out, args.publish)
