"""Post-lock paired search on every native terminal, including all 629s."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nni, parse, proper, table
from a15_founder_expand import extract, price, write_check
from a15_founder_grammar import literal
from a15_founder_native import digest, measurements, read
from t16_founder_starts import DONOR, tbr
from t18_founder_addresses import Shape, apply, encode, trajectories
from t18_founder_predict import Bank, attest


def add(rules, t):
    for m, children in literal(t).items():
        rules[m].add(children)


def recount(e, rules, out, label, rows):
    """Price a finite grammar, keeping tied profile witnesses."""
    meter = Counter()
    best, roots = price(e, rules, meter, 1200000)
    head = [label, len(rules), sum(map(len, rules.values())), meter["joins"], meter["peak"]]
    if best is None:
        rows.append(head + [None] * 4)
        return
    live, ids = extract(roots)
    total = sum(r.count for r in roots)
    rows.append(head + [best, total, len(live), sum(len(x.splits) for x in live)])
    write_check(e, out, f"terminal-{label}", live, ids, best, total)
    witness = {}
    for state in live:
        if state.splits:
            a, b = state.splits[0]
            witness[state] = e.join(witness[a], witness[b])
        else:
            witness[state] = e.tips[state.mask]
    example = witness[roots[0]]
    check(e.score(example) == best, "incorrect representative")
    e.verify({best: [proper(example)]})
    e.export(example, out / f"terminal-{label}.pb")


def search(root, out, publish):
    attest(out)
    e = Experiment(root)
    bank = Bank(out, e)
    verify = defaultdict(set)
    actions = set(bank.known) | {(*a, 0) for a in (*bank.abc, bank.x, bank.y)}
    for m, d, x in bank.known:
        if x and d:
            actions.update([(m, 0, x), (m, d, 0)])
    order = sorted(actions)
    table(out / "terminal-menu.tsv", "id m d x prior", [[i, *encode(a), int(a in bank.events)]
                                                        for i, a in enumerate(order)])
    records, accepted, offers, chart = [], [], [], []
    base, first, pair = [defaultdict(set) for _ in range(3)]
    folder = out / "second"
    folder.mkdir(exist_ok=True)
    for n, seq in trajectories(out).items():
        t = Shape(e, parse(seq[-1]["clades"]))
        anchor = t.render(e)
        source = e.score(anchor)
        check(source == int(seq[-1]["score"]), "invalid terminal")
        for pool in (base, first, pair):
            add(pool, anchor)
        available = {j for j, a in enumerate(order) if t.legal(a)}
        candidates, local = defaultdict(list), defaultdict(list)
        count = Counter()
        best = source
        seen, initial_keys = set(), set()
        before = e.work.copy()
        for i in sorted(available):
            single = apply(e, anchor, order[i])
            cost = e.score(single)
            check(cost >= source, "profitable action after flat native TBR")
            if cost > source + 1:
                continue
            count["admitted"] += 1
            if single.key not in initial_keys:
                initial_keys.add(single.key)
                candidates[cost].append((i, order[i], single))
                seen.add(single.key)
                add(first, single)
                add(pair, single)
            active = Shape(e, proper(single))
            for j, act in enumerate(order):
                if not active.legal(act):
                    continue
                count["pairs"] += 1
                child = apply(e, single, act)
                price_now = e.score(child)
                hidden = j not in available
                count["hidden"] += int(hidden)
                if price_now <= source:
                    count["retained"] += 1
                    count["new_retained"] += int(hidden)
                    strict = price_now < source
                    if strict:
                        verify[price_now].add(proper(child))
                        best = min(price_now, best)
                    if child.key != anchor.key and child.key not in seen:
                        seen.add(child.key)
                        add(pair, child)
                        accepted.append([n, i, j, int(hidden), source, cost, price_now, child.key.hex()])
        bill = e.work - before
        # Controls are disjoint by endpoint. Sample without replacement
        # at the same first score within each receiver and budget.
        initial = e.work.copy()
        for i, (act, _, _) in enumerate(nni(anchor)):
            t1 = e.move(anchor, act)
            p = e.score(t1)
            if p <= source + 1 and t1.key not in seen:
                local[p].append((i, (*act, 0), t1))
        control_bill = e.work - initial
        rng = Random(int(anchor.key.hex()[:16], 16) + 903312)
        for v in (source, source + 1):
            rng.shuffle(candidates[v])
            rng.shuffle(local[v])
            limit = min(2, len(candidates[v]), len(local[v]))
            for origin, samples in (("remembered", candidates), ("nni", local)):
                for rank, (i, action, tree) in enumerate(samples[v][:limit]):
                    name = f"{n}-{v}-{rank}-{origin}"
                    pb = folder / f"{name}.pb"
                    verify[v].add(proper(tree))
                    e.export(tree, pb)
                    offers.append([name, n, origin, rank, i, *encode(action), source, v,
                                   tree.key.hex(), digest(pb)])
        records.append([n, source, len(available), count["admitted"], len(candidates[source]),
                        len(candidates[source+1]), count["pairs"], count["hidden"], count["retained"],
                        count["new_retained"], len(seen), best, bill["probe"], bill["join"],
                        control_bill["probe"], control_bill["join"]])
        print(n, source, best, len(seen), flush=True)
    e.verify(verify)
    table(out / "terminal-pairs.tsv", "lineage first second hidden initial prefix final key", accepted)
    table(out / "terminal-offers.tsv", "sample lineage panel rank id m d x source price key sha256", offers)
    table(publish / "t18-founder-terminal.tsv", "lineage source legal admitted neutral uphill second hidden "
          "retained hidden_retained distinct best probes joins nni nni_joins", records)
    for title, pool in (("native", base), ("one", first), ("two", pair)):
        recount(e, pool, out, title, chart)
    table(publish / "t18-founder-pool.tsv", "panel spans splits joins peak best distinct states rules", chart)
    table(out / "terminal-cost.tsv", "metric count", sorted(e.work.items()))


def full(root, out, publish):
    attest(out)
    e = Experiment(root)
    e.memo = {}
    verify, rows = defaultdict(set), []
    exe = root / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check(digest(exe) == DONOR, "TBR binary changed")
    for offer in read(out / "terminal-offers.tsv"):
        name = offer["sample"]
        folder = out / "second" / name
        path = folder.with_suffix(".pb")
        check(digest(path) == offer["sha256"], "changed prefix")
        result = next(tbr(e, exe, path, folder, name))
        price_after, _, masks, _ = measurements(folder / "0.pb", e.ranks, e.identity, e.columns)
        check(result[4] == int(offer["price"]) and result[5] == price_after, "bad second step")
        clades = frozenset(masks - e.tips.keys() - {e.full})
        verify[price_after].add(clades)
        rows.append([name, offer["lineage"], offer["panel"], offer["rank"], offer["source"], result[4],
                     result[5], result[10], result[13], result[3]])
    e.verify(verify)
    table(publish / "t18-founder-second.tsv", "sample lineage panel rank source price best work both sha256", rows)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    p.add_argument("--full", action="store_true")
    args = p.parse_args()
    (full if args.full else search)(args.root, args.out, args.publish)
