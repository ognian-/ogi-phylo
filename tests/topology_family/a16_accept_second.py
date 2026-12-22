"""Recompute the bounded second reopen from original clades and compare languages.

python3 -B tests/topology_family/a16_accept_second.py RESULTS_ROOT SECOND_OUTPUT NEW_WORK_DIR
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import Experiment, check, nni, parse, table
from a15_founder_expand import extract, nominations, price, write_check
from a15_founder_grammar import literal, add
from a15_founder_native import read
from a16_accept_grammar import A15, Grammar
from a16_accept_repeat import differences, projected


def overlap(a, b):
    # A common named tree has the same response and cost in both DAGs.
    # This leaves at most one possible matched state per row.
    match = [b.groups.get(m, {}).get((p, c)) for m, p, c in a.rows]
    count = [0] * len(a.rows)
    for i in a.order:
        if match[i] is None:
            continue
        if not a.rules[i]:
            count[i] = 1
        else:
            count[i] = sum(count[x] * count[y] for x, y in a.rules[i] if
                           (match[x], match[y]) in b.rules[match[i]])
    return sum(count[i] for i in a.roots)


def main(source, panel, out):
    out.mkdir()
    e = Experiment(source)
    raw = defaultdict(set)
    for row in read(source / A15 / "founder/starts.tsv"):
        tree = e.read(parse(row["clades"]))
        for p, (x, y) in literal(tree).items():
            add(raw, p, x, y)
        for (x, y), _, p in nni(tree):
            add(raw, x | y, x, y)
            add(raw, p, x | y, p ^ (x | y))
    native = {r["panel"]: r for r in read(panel / "expansion.tsv")}
    ledger = []
    solved = {}
    for step, name in enumerate(("nni", "wave-1", "wave-2", "pooled")):
        stats = Counter()
        best, roots = price(e, raw, stats, 12000000)
        check(best is not None, "strict profile limit")
        live, ids = extract(roots)
        total = sum(v.count for v in roots)
        rules = sum(len(v.splits) for v in live)
        tally = [len(raw), sum(map(len, raw.values())), stats["joins"], best, total, len(live), rules]
        if name in native:
            check(tally == [int(native[name][k]) for k in ("parents", "splits", "joins", "best", "optimum",
                                                           "live_states", "live_rules")], "native result changed")
        write_check(e, out, name, live, ids, best, total)
        g = solved[name] = Grammar(e, out / (name + ".tsv"), best)
        digest = g.canonical()
        if step in (1, 2):
            check(Grammar(e, panel / (name + ".tsv"), best).canonical() == digest,
                  "native response grammar differs")
        ledger.append([name, *tally, digest])
        print(name, *tally, flush=True)
        if step <= 1:
            contacts = sorted(nominations(live))
            check(len(contacts) == int(native[name]["contacts"]), "lost contact")
            for p, a, b, s in (contacts[:4096] if step else contacts):
                for x, y in ((a, b), (b, a)):
                    add(raw, x | s, x, s)
                    add(raw, p, x | s, y)
        elif step == 2:
            raw = projected(g)
            for tag in ("splice", "reprice"):
                h = solved[tag] = Grammar(e, panel / (tag + ".tsv"), best)
                for m, splits in projected(h).items():
                    raw[m].update(splits)
        del live, ids, roots
    table(out / "second.tsv", "case parents splits joins best count states rules canonical", ledger)
    combinations = []
    for label in ("splice", "reprice"):
        a, b, c = solved["wave-2"], solved[label], solved["pooled"]
        both = overlap(a, b)
        check(both == overlap(b, a) and overlap(a, c) == a.total and overlap(b, c) == b.total,
              "bad intersection")
        combinations.append([label, a.total, b.total, both, a.total + b.total - both, c.total])
    table(out / "overlap.tsv", "comparison wave_two other intersection union pooled", combinations)
    c.materialize(e, out / "pooled.pb", differences(b, c))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("source", "panel", "out"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.source, args.panel, args.out)
