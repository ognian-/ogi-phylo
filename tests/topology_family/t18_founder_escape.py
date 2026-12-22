"""Recover exact paired witnesses from the sampled second scans.

Replay on all original terminals, including the twelve lineages not
sampled for discovery. The original terminal scores are already known.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict, deque
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import digest, measurements, read
from t18_founder_addresses import Shape, apply, decode, describe, encode, trajectories
from t18_founder_predict import attest


def tree(e, p, pin):
    check(digest(p) == pin, "changed witness")
    _, _, m, _ = measurements(p, e.ranks, e.identity, e.columns)
    return Shape(e, frozenset(m - e.tips.keys() - {e.full}))


def recover(e, out, publish):
    offers = {r["sample"]: r for r in read(out / "terminal-offers.tsv")}
    prior = set(map(decode, read(out / "terminal-menu.tsv")))
    counts = Counter()
    for r in read(publish / "t18-founder-second.tsv"):
        if int(r["best"]) >= int(r["source"]) or r["panel"] != "remembered":
            continue
        p = out / "second" / r["sample"]
        row = offers[r["sample"]]
        a = decode(row)
        s = tree(e, p.with_suffix(".pb"), row["sha256"])
        t = tree(e, p / "0.pb", r["sha256"])
        b = describe(e, s, t, t.render(e).key.hex())
        check(a in prior and b and b not in prior, "remembered pair contradiction")
        counts[a, b] += 1
    ranked = sorted(counts, key=lambda ab: (-counts[ab], ab))
    table(publish / "t18-founder-motifs.tsv", "id count m d x m2 d2 x2",
          [[i, counts[a, b], *encode(a), *encode(b)] for i, (a, b) in enumerate(ranked)])
    return ranked


def closure(e, name, anchor, letters, ranked, pairs):
    """All distinct endpoints with each of the five letters used at most once."""
    origin = e.score(anchor)
    before = e.work.copy()
    seen = set()
    reached = {anchor.key}
    frontier = deque([(anchor, ())])
    best, winning = anchor, ()
    tests = 0
    while frontier:
        tree0, word = frontier.popleft()
        state = (tree0.key, frozenset(word))
        if state in seen:
            continue
        seen.add(state)
        if e.score(tree0) < e.score(best):
            best, winning = tree0, word
        t = Shape(e, proper(tree0))
        for i, a in enumerate(letters):
            if i in word:
                continue
            tests += 1
            if not t.legal(a):
                continue
            child = apply(e, tree0, a)
            check(child, "invalid witness")
            reached.add(child.key)
            frontier.append((child, (*word, i)))
            if len(word) == 1:
                b = letters[word[0]]
                named = (b, a) in ranked or (a, b) in ranked
                pairs.append([name, word[0], i, int(named), origin, e.score(tree0), e.score(child)])
    bill = e.work - before
    return best, [",".join(map(str, winning)) or "-", len(reached), tests, bill["probe"], bill["join"]]


def run(root, out, publish):
    attest(out)
    e = Experiment(root)
    ranked = recover(e, out, publish)
    letters = list(dict.fromkeys(a for motif in ranked for a in motif))
    check(len(letters) == 5, "unexpected menu")
    records, ledger, checked = [], [], defaultdict(set)
    pairs, chains = [], []
    for cohort, directory in (("discovery", out), ("held", out / "validation")):
        for name, path in trajectories(directory).items():
            anchor = Shape(e, parse(path[-1]["clades"])).render(e)
            source = best = e.score(anchor)
            check(source == int(path[-1]["score"]), "source")
            before = e.work.copy()
            first = None
            for i, (a, b) in enumerate(ranked):
                values = []
                for p, q in ((a, b), (b, a)):
                    tree1 = apply(e, anchor, p) if Shape(e, proper(anchor)).legal(p) else None
                    tree2 = apply(e, tree1, q) if tree1 and Shape(e, proper(tree1)).legal(q) else None
                    if tree1:
                        check(e.score(tree1) >= source, "terminal one-step improvement")
                    values.extend([e.score(t) if t else "-" for t in (tree1, tree2)])
                    if tree2 and e.score(tree2) < source:
                        checked[e.score(tree2)].add(proper(tree2))
                        best = min(best, e.score(tree2))
                        if first is None:
                            first = tree2
                ledger.append([name, i, source, *values])
            bill = e.work - before
            pin = "-"
            if first:
                pb = out / f"escape-{name}.pb"
                e.export(first, pb)
                pin = digest(pb)
            records.append([cohort, name, source, best, bill["probe"], bill["join"], pin])
            final, costs = closure(e, name, anchor, letters, ranked, pairs)
            score = e.score(final)
            check(score <= best, "closure omitted pair")
            checked[score].add(proper(final))
            pb = out / f"compound-{name}.pb"
            e.export(final, pb)
            chains.append([cohort, name, source, best, score, *costs, digest(pb)])
    e.verify(checked)
    table(out / "compound-menu.tsv", "id m d x", [[i, *encode(a)] for i, a in enumerate(letters)])
    table(out / "compound-pairs.tsv", "lineage first second named source prefix final", pairs)
    table(publish / "t18-founder-compound.tsv",
          "cohort lineage source pair best word trees tests probes joins sha256", chains)
    table(out / "escape.tsv", "lineage id source first pair second reverse", ledger)
    table(publish / "t18-founder-escape.tsv", "cohort lineage source best probes joins first_sha256", records)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    run(a.root, a.out, a.publish)
