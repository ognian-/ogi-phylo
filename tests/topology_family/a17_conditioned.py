"""Independent 628 search within verified disjoint d10 pieces.

Restrict a donor to one representative per required block. Replace each
representative with the complete child grammar. Add NNIs at free vertices,
enforcing bans and required clades on every rebuilt witness.
"""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from time import process_time

from a15_founder import Experiment, check, parse, tags, table
from a15_founder_grammar import literal, chart
from a15_temporal import rows
from a17_transfer import baseline


def samples(e, historical, recent):
    seen = set()
    for path in (recent, historical):
        last = {}
        for r in rows(path/"parent-history.tsv"):
            if r["phase"] == "tbr":
                last[r["lineage"]] = r
        for r in last.values():
            if r["key"] in seen:
                continue
            seen.add(r["key"])
            t = e.read(parse(r["clades"]))
            check(e.score(t) == int(r["score"]) and t.key.hex() == r["key"], "donor score")
            yield tuple(sorted(literal(t).items()))


def levels(e, req):
    groups = {c: [] for c in req | {e.full}}
    top = sorted(groups)
    for c in (*sorted(req), *e.tips):
        parent = next(m for m in top if c != m and c & m == c)
        groups[parent].append(c)
    for m, parts in groups.items():
        check(len(parts) >= 2 and sum(parts) == m, "nonlaminar constraints")
    return groups


def project(groups, donors, req, ban, representatives):
    # Every substitution leaves the clades in req intact. A banned clade
    # can leave the restricted grammar empty. This is never proof of absence.
    split = set()
    for m, cells in sorted(groups.items()):
        if len(cells) == 2:
            split.add((m, min(cells), max(cells)))
            continue
        if len(cells) <= 5:
            # Close small skeletons over all of their compatible splits.
            for k in range(1, (1 << len(cells))-1):
                a = sum(x for i, x in enumerate(cells) if k >> i & 1)
                for j in range(1, 1 << len(cells)):
                    if j & k or j >= k:
                        continue
                    b = sum(x for i, x in enumerate(cells) if j >> i & 1)
                    split.add((a | b, min(a, b), max(a, b)))
            continue
        for rule in representatives:
            reps = {rule(c): c for c in cells}
            for donor in donors:
                active = reps.copy()
                for parent, (x, y) in donor:
                    l, r = active.get(x, 0), active.get(y, 0)
                    if l and r:
                        split.add((l | r, min(l, r), max(l, r)))
                    if l or r:
                        active[parent] = l | r
                check(active[donor[-1][0]] == m, "incorrect projection")
    return split


def add_contacts(splits, req):
    by_span = defaultdict(list)
    for m, a, b in splits:
        by_span[m].append((a, b))
    result = set(splits)
    for p, l, r in splits:
        for x, y in ((l, r), (r, l)):
            if x in req:
                continue
            for i, j in by_span[x]:
                for a, b in ((i, j), (j, i)):
                    d = a | y
                    result.add((d, min(a, y), max(a, y)))
                    result.add((p, min(b, d), max(b, d)))
    return result


def bounded(e, grammar, width):
    """Cap distinct Fitch responses at each span. Count only retained derivations."""
    states = {c: [(0, x.profile, 1, None)] for c, x in e.tips.items()}
    work, trimmed = 0, False
    for m in sorted(grammar):
        rows = {}
        for a, b in sorted(grammar[m]):
            work += len(states[a])*len(states[b])
            for l in states[a]:
                for r in states[b]:
                    z, change = e.fitch.join(l[1], r[1])
                    cost = l[0] + r[0] + change
                    old = rows.get(z)
                    if old is None or cost < old[0]:
                        rows[z] = [cost, z, l[2]*r[2], (m, l, r)]
                    elif old[0] == cost:
                        old[2] += l[2]*r[2]
        trimmed |= len(rows) > width
        states[m] = sorted(rows.values())[:width]
    roots = [(row[0]+e.fitch.join(row[1], e.fitch.leaves[0])[1], row) for row in states[e.full]]
    score, best = min(roots)
    count = sum(row[2] for v, row in roots if v == score)
    stack, tree = [best], set()
    while stack:
        r = stack.pop()
        if r[3] is not None:
            m, left, right = r[3]
            stack.extend((left, right))
            tree.add(m)
    tree.remove(e.full)
    return score, count, frozenset(tree), work, trimmed


def price(e, splits, req, ban, width):
    live = set(e.tips)
    grammar = defaultdict(set)
    for m, a, b in sorted(splits):
        if m not in ban and a in live and b in live:
            grammar[m].add((a, b))
            live.add(m)
    if e.full not in live:
        return None, None, None, "empty", 0
    # Reverse reachability removes dead subtrees before the full DP.
    reachable = {e.full}
    for m in sorted(list(grammar), reverse=True):
        if m not in reachable:
            del grammar[m]
        else:
            for a, b in grammar[m]:
                reachable.update((a, b))
    cost, count, tree, work, trimmed = bounded(e, grammar, width)
    if not trimmed and work <= 5000:
        ref = chart(e, grammar)
        check((cost, count) == ref[:2], "untrimmed chart disagreement")
    check(req <= tree and not tree & ban and e.score(e.read(tree)) == cost, "failed witness")
    return cost, count, tree, "beam" if trimmed else "priced", work


def run(root, fresh, out, limit, width):
    out.mkdir(exist_ok=True, parents=True)
    e = Experiment(root)
    donors = list(samples(e, root/"larch3-A16-B16.MlbTX4vQ/founder", fresh))
    all_rows = baseline(root)
    by_mass = sorted(all_rows, key=lambda x: (-int(all_rows[x]["mass"]), x))
    by_chart = sorted(all_rows, key=lambda x: (-int(all_rows[x]["max_cells"]), x))
    leaders = {}
    for pair in by_mass:
        leaders.setdefault(pair[0], pair)
    names = [set(k for k, _ in donor) for donor in donors]
    def distance(item):
        r = all_rows[item]
        req, ban = parse(r["required"]), parse(r["forbidden"])
        return min(len(req - rights)+len(ban & rights) for rights in names)
    near = sorted(by_mass, key=distance)
    order = list(dict.fromkeys([*by_mass[:32], *by_chart[:32], *near[:24], *leaders.values()]))
    table(out/"queue.tsv", "rank box piece distance mass chart closest leader",
          ([idx, *key, distance(key), int(key in by_mass[:32]), int(key in by_chart[:32]),
            int(key in near[:24]), int(key in leaders.values())] for idx, key in enumerate(order)))
    measurements, proofs = [], []
    selected = {}
    for idx, (box, piece) in enumerate(order[:limit]):
        r = all_rows[box, piece]
        req, ban = parse(r["required"]), parse(r["forbidden"])
        groups = levels(e, req)
        a = project(groups, donors, req, ban, (lambda x: x & -x, lambda x: 1 << (x.bit_length()-1)))
        for k in (0, 1):
            if k:
                a = add_contacts(a, req)
            score, n, tree, status, work = price(e, a, req, ban, width)
            measurements.append([idx, box, piece, k, len(req), len(ban), len(a), work, status, score if score is not None else "-", n if n is not None else "-"])
            if tree is not None:
                proofs.append([idx, box, piece, k, score, tags(tree)])
                if score not in selected or score <= 629:
                    selected.setdefault(score, set()).add(tree)
        if idx % 20 == 0:
            print(idx, box, piece, "best", min(selected, default="-"), round(process_time(), 1), flush=True)
            table(out/"progress.tsv", "rank box piece wave require ban splits joins status score count", measurements)
    table(out/"charts.tsv", "rank box piece wave require ban splits joins status score count", measurements)
    table(out/"witnesses.tsv", "rank box piece wave score clades", proofs)
    if selected:
        e.verify({min(selected): selected[min(selected)]})
    print("Sankoff", {k: len(v) for k, v in selected.items()})


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("source", "founders", "out"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--limit", type=int, default=1684)
    cli.add_argument("--width", type=int, default=2)
    args = cli.parse_args()
    run(args.source, args.founders, args.out, args.limit, args.width)
