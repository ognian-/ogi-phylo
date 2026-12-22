"""Audit materialized donor witnesses and all 63 de novo founder subsets."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
import json
from pathlib import Path

from a15_founder import Experiment, check, measurements, nni, proper, table
from a15_founder_expand import extract, price
from a15_founder_grammar import literal, add
from a15_founder_native import digest, read
from a16_accept_grammar import A15, Grammar


def observed(e, path):
    value, _, present, _ = measurements(path, e.ranks, e.identity, e.columns)
    tree = e.read(frozenset(present - e.tips.keys() - {e.full}))
    check(e.score(tree) == value, "wrong literal price")
    return tree


def de_novo(e, source, out):
    bases = []
    for path in (source / "fresh-de-novo.list").read_text().splitlines():
        tree = observed(e, Path(path))
        check(e.score(tree) > 629, "founder already attained 629")
        base = literal(tree)
        expanded = defaultdict(set)
        for (x, y), _, p in nni(tree):
            add(expanded, x | y, x, y)
            add(expanded, p, x | y, p ^ (x | y))
        bases.append((base, expanded))
    results = []
    for size in range(1, len(bases) + 1):
        for chosen in combinations(range(len(bases)), size):
            rules = defaultdict(set)
            for i in chosen:
                for m, (a, b) in bases[i][0].items():
                    add(rules, m, a, b)
            for mode in ("base", "nni"):
                if mode == "nni":
                    for i in chosen:
                        for m, proposals in bases[i][1].items():
                            rules[m].update(proposals)
                work = Counter()
                best, roots = price(e, rules, work, 1000000)
                check(best is not None, "unfinished de novo chart")
                count = sum(r.count for r in roots)
                if size == len(bases) and mode == "nni":
                    native = read(source / "fresh-de-novo/expansion.tsv")[0]
                    check(count == int(native["optimum"]) and best == int(native["best"]), "de novo replay")
                live, _ = extract(roots)
                trees = {}
                for state in live:
                    if state.splits:
                        l, r = state.splits[0]
                        v = e.join(trees[l], trees[r])
                    else:
                        v = e.tips[state.mask]
                    trees[state] = v
                tree = trees[roots[0]]
                check(e.score(tree) == best, "wrong subset price")
                results.append([mode, size, ",".join(str(32101 + i) for i in chosen), work["joins"],
                                best, count, tree.key.hex()])
    check(len(results) == 126, "missing subsets")
    table(out / "de-novo.tsv", "grammar size lineages joins best count witness", results)


def census(g, old):
    """Split usage conditional on the 294-tip contact. Charge absent trees separately."""
    target, = {sum(pair) for pair in old}
    freq = Counter()
    for i in g.groups.get(target, {}).values():
        for a, b in g.rules[i]:
            key = g.rows[a][0], g.rows[b][0]
            freq[old.get(key, 0)] += g.count[a] * g.count[b] * g.above[i]
    check(sum(freq.values()) == g.hits.get(target, 0), "contact tally")
    return [g.total - sum(freq.values()), freq[2], freq[4], freq[0]]


def main(source, panel, out):
    out.mkdir()
    e = Experiment(source)
    old = {tuple(sorted((int(r["left"], 16), int(r["right"], 16)))): int(r["bit"])
           for r in read(source / A15 / "temporal/temporal-rights.tsv") if int(r["bit"]) in (2, 4)}
    check(len(old) == 2, "wrong donor rights")
    de_novo(e, panel, out)
    records, examples = [], defaultdict(set)
    for r in read(panel / "panels.tsv"):
        mode = r["panel"]
        if mode not in ("splice", "reprice", "wave-2"):
            continue
        file, field = {"splice": ("witness.pb", "splice_witness_sha256"),
                       "reprice": ("reprice.pb", "witness_sha256"),
                       "wave-2": ("wave-2.pb", "second_witness_sha256")}[mode]
        folder = panel / r["case"]
        path = folder / file
        check(digest(path) == json.loads((folder / "RESULT.json").read_bytes())[field], "changed endpoint")
        tree = observed(e, path)
        score = int(r["best"])
        g = Grammar(e, folder / (mode + ".tsv"), score)
        check(g.total == int(r["optimum"]) and len(g.rows) == int(r["live_states"]) and
              sum(map(len, g.rules)) == int(r["live_rules"]) and g.contains(tree) and
              e.score(tree) == score, "invalid named grammar or materialized endpoint")
        records.append([r["case"], mode, score, g.total, *census(g, old), tree.key.hex(), g.canonical()])
        examples[score].add(proper(tree))
        print(*records[-1][:3], flush=True)
        del g
    e.verify(examples)
    table(out / "donors.tsv", "case panel score count absent old_2 old_4 other witness canonical", records)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("source", "panel", "out"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.source, args.panel, args.out)
