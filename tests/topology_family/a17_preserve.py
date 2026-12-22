"""Preserve an active d10 witness through coherent contact expansion.

Target the nearest disjoint cells from a17_conditioned. Reconstruct the
hierarchy from the required sets, then resolve only the banned vertices of
each projected donor before reopening its free edges. This is a finite search.
"""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, nodes, parse, proper, table, tags
from a15_founder_grammar import literal, chart
from a15_temporal import rows
from a17_conditioned import add_contacts, levels, project, samples
from a17_transfer import baseline


def repair(e, donor, groups, req, ban):
    # Forbid by contracting each banned edge and replacing its junction
    # with all binary resolutions. No vertex crossing a requirement can enter.
    chosen = set(req)
    for m, cells in sorted(groups.items()):
        if len(cells) <= 5:
            continue
        partial = project({m: cells}, [donor], req, ban, (lambda x: x & -x,))
        chosen.update(p for p, _, _ in partial if p != e.full and p not in ban)
    hierarchy = levels(e, chosen)
    if max(map(len, hierarchy.values())) > 9:
        return None
    menu = defaultdict(set)
    for m, cells in hierarchy.items():
        subset = [0]
        for c in cells:
            subset += [s | c for s in subset]
        for mask in range(1, len(subset)):
            if subset[mask] in ban:
                continue
            sub = mask & (mask-1)
            while sub:
                x, y = subset[sub], subset[sub ^ mask]
                if x < y and x not in ban and y not in ban:
                    menu[subset[mask]].add((x, y))
                sub = (sub-1) & mask
    reachable = set(e.tips)
    for m in sorted(list(menu)):
        menu[m] = {(a, b) for a, b in menu[m] if a in reachable and b in reachable}
        if menu[m]:
            reachable.add(m)
        else:
            del menu[m]
    if e.full not in reachable:
        return None
    score, _, w, _, _, _ = chart(e, menu, limit=50000)
    if w is None:
        return None
    tree = e.read(w)
    check(req <= w and not w & ban and e.score(tree) == score, "projection")
    return tree


def search(e, splits, tree, req, ban, width, protect=True):
    # Each incumbent span has a concrete response. Keep it even if it is
    # expensive locally. A cheaper realization at the exact same response
    # is also sufficient. Root pruning uses the reference price.
    before = e.score(tree)
    protected = {node.mask: node for node in nodes(tree) if node.left}
    states = {c: [x] for c, x in e.tips.items()}
    rules = defaultdict(list)
    for m, a, b in sorted(splits):
        if not (a in ban or b in ban or m in ban):
            rules[m].append((a, b))
    work = kept = 0
    for m in sorted(rules):
        rows = {}
        for a, b in rules[m]:
            for x in states.get(a, ()):
                for y in states.get(b, ()):
                    work += 1
                    p, delta = e.fitch.join(x.profile, y.profile)
                    cost = x.cost + y.cost + delta
                    if p not in rows or cost < rows[p][0]:
                        rows[p] = cost, x, y
        if not rows:
            continue
        if m == e.full:
            p = min(rows, key=lambda p: (rows[p][0]+e.fitch.join(p, e.fitch.leaves[0])[1], p))
            winner = e.join(*rows[p][1:])
            w = proper(winner)
            check((not protect or e.score(winner) <= before) and req <= w and not ban & w, "incumbent regression")
            return winner, work, kept
        order = sorted(rows, key=lambda p: (rows[p][0], p))[:width]
        if protect and m in protected:
            v = protected[m]
            check(v.profile in rows and rows[v.profile][0] <= v.cost, "lost protected profile")
            if v.profile not in order:
                order[-1] = v.profile
                kept += 1
        states[m] = [e.join(*rows[p][1:]) for p in order]
    raise ValueError("unreachable root")


def main(root, fresh, controls, out):
    out.mkdir(exist_ok=True, parents=True)
    e = Experiment(root)
    donors = list(samples(e, root/"larch3-A16-B16.MlbTX4vQ/founder", fresh))
    all_rows = baseline(root)
    schedules = [r for r in rows(controls/"queue.tsv") if int(r["closest"])]
    anchors = defaultdict(list)
    for r in rows(controls/"witnesses.tsv"):
        anchors[int(r["rank"])].append(parse(r["clades"]))
    trials, witnesses = [], []
    for q in schedules:
        idx, box, piece = (int(q[k]) for k in ("rank", "box", "piece"))
        cert = all_rows[box, piece]
        req, ban = parse(cert["required"]), parse(cert["forbidden"])
        groups = levels(e, req)
        def distance(donor):
            rights = set(dict(donor))
            return len(req - rights)+len(ban & rights)
        # Take the six closest donors. Retain the previous beam result too.
        attempts = [repair(e, d, groups, req, ban) for d in sorted(donors, key=distance)[:6]]
        repaired = [t for t in attempts if t is not None]
        initial = [e.read(a) for a in anchors[idx]]
        check(repaired or initial, "no viable skeleton")
        tree = min(repaired + initial, key=e.score)
        start = e.score(tree)
        active = set()
        for donor in repaired+[tree]:
            active.update((m, a, b) for m, (a, b) in literal(donor).items())
        for step in range(3):
            # Preserve admitted contacts. Add only rotations around actual
            # named witnesses and discard impossible cross-products.
            if step:
                basis = active if step == 1 else {(m, a, b) for m, (a, b) in literal(tree).items()}
                active.update(add_contacts(basis, req))
            previous = e.score(tree)
            plain, reference, _ = search(e, active, tree, req, ban, width=8, protect=False)
            tree, work, retained = search(e, active, tree, req, ban, width=8)
            trials.append([idx, box, piece, step, len(repaired), min(map(e.score, initial), default="-"),
                           start, len(active), work, retained, e.score(tree),
                           previous, reference, e.score(plain)])
        witnesses.append((idx, box, piece, e.score(tree), tags(proper(tree))))
        print(idx, box, piece, start, e.score(tree), flush=True)
    table(out/"retained.tsv", "rank box piece step repaired beam start splits joins protected score previous plain_joins plain_score", trials)
    table(out/"retained-trees.tsv", "rank box piece score clades", witnesses)
    verify = defaultdict(set)
    for _, _, _, s, w in witnesses:
        verify[s].add(parse(w))
    e.verify(verify)
    top = min(verify)
    e.export(e.read(min(verify[top], key=tags)), out/"retained.pb")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("source", "founders", "controls", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    main(args.source, args.founders, args.controls, args.out)
