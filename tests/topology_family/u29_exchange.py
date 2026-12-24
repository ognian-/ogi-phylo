"""d10 transfer from integer relaxations to signed, physical tree searches."""
import argparse
import csv
from collections import Counter
from pathlib import Path
from functools import lru_cache
from u29_region import leaves

from a15_founder import Experiment, nodes, proper, named, tags, nni
from a19_repack_rows import terms, parse_terms
from a20_separate import UNIT, verify_primal
from a27_lift_follow import join
from a27_modes_base import current
from a28_cut_support import Support
from a28_tight import install
from campaign import table
from independent import hierarchy, replay
from optimal import check

A28 = "larch3-A28-B28.6yV6R34x"


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def points(data, s):
    src = data / A28 / "cuts"
    live = {int(r["rank"]): r for r in rows(src / "limits.tsv") if int(r["effective"])}
    extra = {}
    for folder in ("first", "later", "bridge"):
        for r in rows(src / folder / "cuts.tsv"):
            extra.setdefault(int(r["rank"]), []).append((parse_terms(r["body"]), int(r["rhs"])))
    for path in ("points.tsv", "first/support-points.tsv", "later/support-points.tsv", "bridge/points.tsv"):
        for r in rows(src / path):
            n = int(r["rank"])
            if n not in live:
                continue
            s.setup(n)
            address = live[n]
            check(s.k == (int(address["box"]), int(address["piece"]), address["path"]), "changed signs")
            raw = parse_terms(r["vector"])
            if "wave" in r:
                raw = {i: UNIT*raw[j] for j, i in enumerate(s.b.copies) if j in raw}
            verify_primal(s.b, s.c, terms(raw), [s.cuts[j] for j in sorted(s.active)])
            check(all(v % UNIT == 0 for v in raw.values()), "fractional witness")
            x = {i: raw.get(i, 0)//UNIT for i in s.b.copies}
            check(s.b.base + sum(x[i]*v for i, v in s.b.copies.items()) == 628, "different target")
            old = sum(sum(x[i]*c for i, c in a.items()) < b for a, b in extra[n])
            g = Support(s)
            ids = []
            for j, opts in g.options.items():
                a, b = g.a.event(j)
                if 0 not in opts and sum(x[i]*v for i, v in a) == b:
                    ids.append(j)
            yield n, r.get("bank") or "bridge-"+r["wave"], old, x, g, tuple(sorted(ids))


def cold(e, path):
    graph = replay.native(path)
    obs, ch, root, score, _ = replay.parse_tree(graph, literal=True)
    check(score == 629 and replay.bound["reference_and_observations_pin"](
        obs, graph.reference, graph.reference_id) == e.identity, "d10 cold changed")

    def visit(v):
        if not ch[v]:
            return e.tips[1 << e.ranks[graph.names[v]]]
        kids = sorted(map(visit, ch[v]), key=lambda k: k.mask)
        z = kids[0]
        for k in kids[1:]:
            z = e.join(z, k)
        return z

    tree = visit(root)
    check(e.score(tree) == 629, "founder refinement")
    return tree


@lru_cache(maxsize=1)
def distances(donor):
    return {(a, b): k.mask.bit_count() for k in nodes(donor) if k.left
            for x, y in ((k.left, k.right), (k.right, k.left))
            for a in leaves(x.mask) for b in leaves(y.mask)}


def resolve(e, donor, need, ban):
    """Contract each daughter to its first named tip. Use the donor's induced
    binary tree on those representatives. Banned merges defer to the closest
    remaining donor pair. Backtrack if the last allowed join is blocked.
    """
    parts = hierarchy(e.n, sorted(need | {e.full}))
    dist = distances(donor)
    made = e.tips.copy()
    for v, kids in parts.items():
        def fill(forest):
            if len(forest) == 1:
                return forest[0][1]
            pairs = []
            for j, (a, t) in enumerate(forest):
                for i in range(j):
                    b, u = forest[i]
                    if t.mask | u.mask in ban:
                        continue
                    size = dist[a, b]
                    pairs.append((size, t.mask | u.mask, i, j))
            for _, _, i, j in sorted(pairs):
                a, t = forest[i]
                b, u = forest[j]
                f = [z for l, z in enumerate(forest) if l != i and l != j]
                candidate = fill(f + [(min(a, b), e.join(t, u))])
                if candidate:
                    return candidate
            return None

        made[v] = fill([(k & -k, made[k]) for k in kids])
        check(made[v] is not None, "failed to materialize required hierarchy")
    return made[e.full]


def refine(e, t, need, ban):
    def swap(node, a, b):
        if node.mask == a.mask:
            return b
        if node.mask == b.mask:
            return a
        if node.mask & (a.mask | b.mask):
            return e.join(swap(node.left, a, b), swap(node.right, a, b))
        return node

    scores = [e.score(t)]
    tried = skipped = 0
    for _ in range(12):
        best = scores[-1], t.key, t
        for (a, b), deleted, root in nni(t):
            tried += 1
            if deleted in need or (root ^ a) in ban:
                skipped += 1
                continue
            other = swap(t, named(t, a), named(t, b))
            score = e.score(other)
            if (score, other.key) < best[:2]:
                best = score, other.key, other
        check(tried == len(scores)*2*(e.n-2), "incomplete NNI pass")
        if best[0] == scores[-1]:
            break
        t = best[-1]
        scores.append(best[0])
    check(need <= proper(t) and not proper(t) & ban, "NNI crossed parent signs")
    return t, scores, tried, skipped


def residual(e, t, b, x):
    pay = Counter()
    for node in nodes(t):
        if node.left:
            missing = e.fitch.empty(node.left.profile & node.right.profile)
            while missing:
                z = missing & -missing
                pay[len(e.columns)-(z.bit_length()-1)//4] += 1
                missing -= z
    missing = e.fitch.empty(t.profile & e.fitch.leaves[0])
    while missing:
        z = missing & -missing
        pay[len(e.columns)-(z.bit_length()-1)//4] += 1
        missing -= z
    d = {i: pay[i]-b.proof.floor[i]-x[i] for i in b.copies}
    check(sum(pay.values()) == e.score(t) == 628 + sum(b.copies[i]*d[i] for i in d), "wrong bill")
    check(all(pay[i]-b.proof.floor[i] == d[j]+x[j] for i, j in b.owner.items()), "copy mismatch")
    return d


def run(w, data):
    w.mkdir()
    s = current(w, data)
    install(s.b)
    e = Experiment(data)
    check(e.columns == s.b.proof.cols, "column order")
    donor = cold(e, s.b.proof.solution / "witness.pb")
    out, witnesses = [], []
    for rank, bank, old, x, g, ids in points(data, s):
        forced, chosen = join(s, [g.options[j] for j in ids])
        check(forced == g.closure(ids) and chosen is not None, "event closure")
        for arm, bits in (("signed", 0), ("common", forced), ("choice", chosen)):
            need = g.fixed | frozenset(m for m in g.a.decode(bits) if m.bit_count() > 1)
            e.work.clear()
            t = resolve(e, donor, need, s.c.ban)
            t, history, probes, skipped = refine(e, t, need, s.c.ban)
            d = residual(e, t, s.b, x)
            displayed = proper(t)
            rights = displayed | e.tips.keys() | {e.full}
            hits = sum(any(set(g.a.decode(h)) <= rights for h in g.options[j]) for j in ids)
            check(arm != "choice" or hits == len(ids), "missing event")
            work = e.work["join"]
            e.export(t, w / f"{rank}-{bank}-{arm}.pb")
            out.append((rank, bank, old, arm, len(g.fixed), len(need), len(ids), hits, history[0],
                        history[-1], sum(s.b.copies[i]*abs(v) for i, v in d.items()),
                        sum(v > 0 for v in d.values()), probes, skipped, work, t.key.hex()))
            witnesses.append((rank, bank, arm, terms({i: v for i, v in x.items() if v}), tags(need), tags(s.c.ban), tags(displayed),
                              ",".join(map(str, history)), ",".join(f"{i}={v}" for i, v in d.items() if v)))
            print(*out[-1][:-1], flush=True)
    table(w/"u29-transfer.tsv",
          "rank bank old_violations arm mandatory required tight hit projected score L1 over probes blocked joins key", out)
    table(w/"witnesses.tsv", "rank bank arm point need ban clades path residual", witnesses)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    a = p.parse_args()
    run(a.out, a.data)
