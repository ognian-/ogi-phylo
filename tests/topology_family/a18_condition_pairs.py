"""Price a finite uphill corridor on the closest A17 box-42 repair."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a15_founder import Experiment, check, proper, table, tags
from a18_condition_contacts import Scanner, read_cases, realize


def run(root, out, rise):
    e = Experiment(root)
    scan = Scanner(out/"contacts.so", e)
    _, r, req, ban, trees = next(item for item in read_cases(e, out) if item[0] == 1)
    origin = trees[0]
    start = e.score(origin)
    check(start == 630 and r["box"] == "42" and r["piece"] == "1", "unmatched start")
    first, priced, joins = scan.scan(origin, req, ban, start+rise)
    print("first", scan.width, scan.constant, len(first), priced, joins, flush=True)
    stats, winners, seen = [], {}, set()
    for action in sorted(first):
        t = realize(e, origin, action, req, ban)
        if t.key in seen:
            continue
        seen.add(t.key)
        answers, legal, work = scan.scan(t, req, ban, start-1)
        answers.sort()
        best = answers[0][0] if answers else "-"
        for second in answers:
            v = realize(e, t, second, req, ban)
            if v.key not in winners:
                winners[v.key] = (len(seen), e.score(v), action[0], hex(action[1]), hex(action[2]),
                                  hex(second[1]), hex(second[2]), v.key.hex(), tags(proper(v)))
                print("hit", len(seen), e.score(v), v.key.hex(), flush=True)
        stats.append((len(seen), action[0], hex(action[1]), hex(action[2]), t.key.hex(),
                      legal, work, len(answers), best))
        if len(seen) % 500 == 0:
            print(len(seen), len(winners), flush=True)
    table(out/"pair-steps.tsv", "rank price cut graft key legal joins strict best", stats)
    table(out/"pair-winners.tsv", "rank score price cut graft cut2 graft2 key clades", winners.values())
    counts = Counter(a[0] for a in first)
    totals = []
    for score in sorted(counts):
        group = [r for r in stats if r[1] == score]
        hits = [v for v in winners.values() if v[2] == score]
        totals.append((42, 1, start, score, priced, joins, counts[score], len(group),
                       sum(v[5] for v in group), sum(v[6] for v in group), sum(v[7] for v in group),
                       len(hits), min((v[1] for v in hits), default="-")))
    table(out/"d10-conditioned-pairs.tsv", "box piece start first root_legal root_joins moves trees "
          "second_legal second_joins strict_paths new_trees best_new", totals)
    print("done", len(seen), len(winners), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--rise", type=int, default=1)
    args = cli.parse_args()
    run(args.source, args.out, args.rise)
