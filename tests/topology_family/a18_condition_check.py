"""Audit protected trajectories and shell witnesses against the named d10 observations."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random

from a13_response_junction import Fitch
from a15_founder import Experiment, Node, check, parse, proper, table, tags
from a15_temporal import rows
from a17_conditioned import add_contacts
from a18_condition_hull import price
from a18_condition_seed import A17, address, cover, restrictions
from a18_conditioned import literal


def check_quotient(e):
    # All rooted binary resolutions of six named leaves. Use random concrete
    # characters to test tied representative multiplicities and crossing scores.
    rng = Random(1809)
    t = copy(e)
    t.n = 6
    t.full = (1 << t.n)-1
    menu = set()
    for c in range(1, t.full+1):
        a = (c-1) & c
        while a:
            if a < (c ^ a):
                menu.add((c, a, c ^ a))
            a = (a-1) & c
    panel = []
    for trial in range(12):
        t.columns = [tuple(1 << rng.randrange(k) for _ in range(t.n+1))
                     for k in (rng.randint(2, 4) for _ in range(1+trial))]
        t.fitch = Fitch(t.columns)
        t.tips = {m: Node(m, q, 0, sha256(bytes([m])).digest()) for m, q in t.fitch.leaves.items() if m}
        full = defaultdict(list, {m: [v] for m, v in t.tips.items()})
        for m, a, b in sorted(menu):
            full[m].extend(t.join(x, y) for x in full[a] for y in full[b])
        literal_scores = Counter(t.score(x) for x in full[t.full])
        ct, size, peak, raw, joins, winner, ties = price(t, menu)
        score = min(literal_scores)
        check(ct == sum(literal_scores.values()) == 945 and t.score(winner) == score
              and ties == literal_scores[score], "tiny count / score")
        panel.append((trial, ct, size, peak, raw, joins, score, ties))
    return panel


def restore(e, r, req, ban):
    rights = parse(r["clades"])
    check(req <= rights and not rights & ban and len(rights) == e.n-2, "wrong cell")
    frontier = e.tips.copy()
    for m in sorted(rights | {e.full}):
        bit = m & -m
        x = frontier.pop(bit)
        b = m ^ x.mask
        y = frontier.pop(b & -b)
        check(y.mask == b, "invalid split")
        frontier[bit] = e.join(x, y)
    t, = frontier.values()
    check(t.key.hex() == r["key"] and e.score(t) == int(r["score"]), "invalid reconstruction")
    return t


def productive(e, menu):
    live = set(e.tips)
    candidates = []
    for m, a, b in sorted(menu):
        if a in live and b in live:
            live.add(m)
            candidates.append((m, a, b))
    selected, live = set(), {e.full}
    for m, a, b in reversed(candidates):
        if m in live:
            live.update((a, b))
            selected.add((m, a, b))
    return selected


def run(root, out):
    e = Experiment(root)
    table(out/"hull-small.tsv", "trial trees classes peak profiles pairs minimum ties", check_quotient(e))
    target = cover(root)
    samples, witness = defaultdict(set), {}
    cases = {int(r["case"]): r for r in rows(out/"cases.tsv")}
    check(len(cases) == 35, "missing cell")
    groups = defaultdict(list)
    for r in rows(out/"seeds.tsv"):
        i = int(r["case"])
        t = restore(e, r, *restrictions(cases[i]))
        groups[i].append(t)
        samples[e.score(t)].add(proper(t))

    def key(r):
        return int(r["case"]), r["arm"], int(r["step"])

    trials = {key(r): r for r in rows(out/"trajectory.tsv")}
    trees = {key(r): r for r in rows(out/"trajectory-trees.tsv")}
    edits = defaultdict(list)
    for r in rows(out/"trajectory-edits.tsv"):
        edits[key(r)].append(r)
    check(trials.keys() == trees.keys() == edits.keys() and len(trees) == 280, "missing trajectory")
    old = {address(r): int(r["score"]) for r in rows(root/A17/"protected/retained-trees.tsv")}
    panel, ledger, joint, solutions = [], [], [], []
    for i, r in cases.items():
        req, ban = restrictions(r)
        box, piece = address(r)
        if int(r["active"]):
            check(target[box, piece] == (req, ban), "changed target")
        start = int(r["start"])
        entry = [i, r["scope"], box, piece, int(r["active"]), start,
                 old[box, piece] if r["scope"] == "original" else "-"]
        union, best = set(), start
        for arm in ("local", "context"):
            t = groups[i][0]
            check(e.score(t) == start, "starting control")
            active = set().union(*(literal(x) for x in groups[i]))
            totals = Counter()
            for step in range(1, 5):
                k = i, arm, step
                row = trials[k]
                before = e.score(t)
                active.update((m, a, b) for m, a, b in add_contacts(active if step == 1 else literal(t), req)
                              if m not in ban and a not in ban and b not in ban)
                contacts = []
                for action in edits[k]:
                    x = e.move(t, (int(action["cut"], 16), int(action["graft"], 16)))
                    check(x.key.hex() == action["key"] and e.score(x) == int(action["score"]), "bad graft")
                    check(req <= proper(x) and not proper(x) & ban, "wrong graft cell")
                    active.update(literal(x))
                    contacts.append(e.score(x))
                direct = min([before, *contacts])
                check(len(active) == int(row["rules"]) and len(contacts) == int(row["chosen"]) == 12,
                      "changed menu")
                t = restore(e, trees[k], req, ban)
                score = e.score(t)
                check(literal(t) <= active, "unoffered production")
                check((before, direct, score) == tuple(int(row[n]) for n in ("before", "direct", "score"))
                      and score <= direct <= before, "regression")
                samples[score].add(proper(t))
                totals.update({n: int(row[n]) for n in row if n not in ("case", "arm")})
                entry.append(score)
            union.update(active)
            best = min(best, e.score(t))
            rights = proper(t)
            matches = [z for z, (a, b) in target.items() if z[0] == box and a <= rights and not rights & b]
            check(len(matches) <= 1 and (not int(r["active"]) or matches == [(box, piece)]), "cover identity")
            entry.append(matches[0][1] if matches else "-")
            witness[e.score(t), t.key] = t
            ledger.append((i, arm, totals["before"]-totals["direct"], totals["direct"]-totals["score"],
                           *(totals[n] for n in "legal joins chosen pairs proxy outer response overflow swaps forced".split())))
        panel.append(entry)
        live = productive(e, union)
        count, size, peak, raw, joins, tree, ties = price(e, live, cap=50000, limit=120000)
        if tree:
            score = e.score(tree)
            rights = proper(tree)
            check(score <= best and req <= rights and not rights & ban and literal(tree) <= live, "joint score")
            samples[score].add(rights)
            witness[score, tree.key] = tree
            solutions.append((i, score, tree.key.hex(), tags(rights)))
        joint.append((i, best, len(live), count, size, peak, raw, joins, e.score(tree) if tree else "-", ties or "-"))
        print("union", i, best, size, peak, joins, joint[-1][-2], flush=True)
    table(out/"d10-conditioned-union.tsv", "case best rules count classes peak profiles pairs minimum ties", joint)
    table(out/"union-trees.tsv", "case score key clades", solutions)
    table(out/"d10-conditioned.tsv", "case scope box piece active start a17 local1 local2 local3 local4 "
          "local_piece context1 context2 context3 context4 context_piece", panel)
    table(out/"d10-conditioned-work.tsv", "case arm direct_gain chart_gain legal joins chosen pairs proxy outer "
          "response overflow swaps forced", ledger)
    for path in ("hull-trees.tsv", "pair-winners.tsv"):
        for r in rows(out/path):
            t = restore(e, r, *restrictions(cases[1]))
            witness[e.score(t), t.key] = t
            samples[e.score(t)].add(proper(t))
    e.verify(samples)
    e.export(witness[min(witness)], out/"conditioned.pb")
    print("Sankoff", e.work["verified"], "witnesses", len(witness), "minimum", min(witness)[0], flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.source, args.out)
