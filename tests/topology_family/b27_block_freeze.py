"""Prefix-only predictions of blocker sets, replacement gaps and counts."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a15_founder import check, proper, table
from a15_founder_native import digest
from b26_block import Avoid, census
from t18_founder_addresses import Shape, apply
from t19_replan import literal_tree
from t20_menu import encode
from t24_predict import contexts, triples
from t25_install import dictionary
from t25_response_acquire import Physical, writepins
import t26_live

HERE = Path(__file__).parent
LOCK = "04839734dcde26b03e1ba7d4f42f0ac6c6aad76800897c382ae0a6eb46aaa069"
MODELS = ("prior", "source", "packet", "combo", "nni", "history")
FILES = ("protocol.txt", "edits.tsv", "plans.tsv", "menus.tsv", "predictions.tsv")
EMPTY = frozenset()


def opening(e, folder, group):
    t26_live.START = 49101
    _, menu, tree, _, _, paid = t26_live.load(e, folder, group)
    candidates = t26_live.packets(e, folder, group)[:8] or [EMPTY]
    check(paid == candidates[0] and paid <= menu and
          len(set(candidates)) == len(candidates), "changed packet protocol")
    base = menu-paid
    check(all(not p & base for p in candidates), "already owned")
    check(literal_tree(tree) <= menu, "unavailable source")
    return base, tree, candidates


def rotation(e, t, seen):
    """Price all rotations by exact exterior context, descending gain, stable ties."""
    charge = Counter()
    _, outside = contexts(e, t, charge)
    choices = []
    baseline = e.score(t)
    for p, c, s in triples(t):
        f, w = outside(p.mask)
        for x, y in ((c.left, c.right), (c.right, c.left)):
            l, u = e.fitch.join(x.profile, s.profile)
            r, v = e.fitch.join(y.profile, f)
            _, z = e.fitch.join(l, r)
            charge["joins"] += 3
            q = w+x.cost+y.cost+s.cost+u+v+z
            if q <= baseline:
                choices.append((q, x.mask, s.mask))
    for q, x, s in sorted(choices, key=lambda a: a[0]):
        u = e.move(t, (x, s))
        check(e.score(u) == q, "rotated price")
        if u.key not in seen:
            return u, charge
    return t, charge


def historical(e, t, rank):
    shape = Shape(e, proper(t))
    winner = t
    best = e.score(t)
    charge = Counter()
    for _, _, action in rank:
        charge["scans"] += 1
        if not shape.legal(action):
            continue
        u = apply(e, t, action)
        check(u is not None, "illegal address")
        value = e.score(u)
        if value < best:
            best, winner = value, u
        charge["tested"] += 1
        if charge["tested"] >= 24:
            break
    return winner, charge


def proposals(e, g, t, candidates, base, rank, edits):
    added = {}
    source = literal_tree(t)
    for mode in ("nni", "history"):
        u = t
        menu = source
        seen = {t.key}
        for h in (1, 2):
            start = e.work["join"]
            old = u
            u, bill = rotation(e, u, seen) if mode == "nni" else historical(e, u, rank)
            seen.add(u.key)
            menu |= literal_tree(u)
            edits.append([g, mode, h, old.key.hex(), u.key.hex(), e.score(u), bill["scans"],
                          bill["tested"], e.work["join"]-start+bill["joins"]])
            added[mode, h] = menu
    for j, p in enumerate(candidates):
        actual = base | p
        rest = [v for v in candidates if v != p]
        for h in (1, 2):
            stress = actual.union(*rest[:h])
            combo, count = actual | source, 0
            for v in rest:
                if v-combo:
                    combo |= v
                    count += 1
                if count == h:
                    break
            menus = [actual, actual | source, stress, combo,
                     actual | added["nni", h], actual | added["history", h]]
            for mode, menu in zip(MODELS, menus, strict=True):
                yield j, mode, h, menu


def freeze(root, folder, out):
    out.mkdir(exist_ok=True, parents=True)
    spec = HERE/"b27_block_protocol.txt"
    check(digest(spec) == LOCK, "changed cohort")
    if (out/"freeze.sha256").exists():
        check((out/"freeze.sha256").read_text() == writepins(out, FILES), "corrupt lock")
    e = Physical(root, "d10")
    rank = dictionary(root)
    plans, edits, menus, predictions = [], [], [], []
    for g in range(10):
        base, tree, candidates = opening(e, folder, g)
        jobs = {}
        for j, mode, h, menu in proposals(e, g, tree, candidates, base, rank, edits):
            index, sources = jobs.setdefault(menu, (len(jobs), set()))
            sources.add(j)
            plans.append([g, j, mode, h, index, encode(menu-(base | candidates[j])) or "-"])
        openings = {j: census(e, base | p) for j, p in enumerate(candidates)}
        initial = {j: t[3] for j, t in openings.items()}
        for menu, (index, sources) in jobs.items():
            j = next((i for i in sources if menu == base | candidates[i]), None)
            s, n, factors, current = openings[j] if j is not None else census(e, menu)
            quote = Avoid(e, menu)
            check(quote.base == (s, n), "opening chart")
            all_bans = sorted(set(current).union(*(initial[j] for j in sources)))
            live = set(current)
            for b in all_bans:
                gap, count = quote.quote(b)
                check(b not in live or gap != 0, "claimed blocker failed")
                predictions.append([g, index, encode(b), int(b in live), gap, count])
            menus.append([g, index, s, n, len(factors), len(current), len(all_bans),
                          quote.cost, quote.pairs-quote.cost])
        print("B27 opening", g, len(candidates), "receivers", len(jobs), "charts", flush=True)
    (out/"protocol.txt").write_bytes(spec.read_bytes())
    table(out/"plans.tsv", "group packet model h index added", plans)
    table(out/"edits.tsv", "group model h source proposal price scans tested joins", edits)
    table(out/"menus.tsv", "group index price count factors blockers queries pairs repair", menus)
    table(out/"predictions.tsv", "group index ban current gap n", predictions)
    lock = out/"freeze.sha256"
    lock.write_text(writepins(out, FILES))
    print("B27 wave-one lock", digest(lock), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("data", "temporal", "out"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    freeze(a.data, a.temporal, a.out)
