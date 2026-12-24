"""An exploratory, exact follow-up of the last A28 d10 integer point.

A common dual row can be valid across all options of a tight event even
when the options have no extra clade in common. Recheck reduced premises
using explicit named clade sets. The solver only proposes branching prices.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from pathlib import Path

from a15_founder import tags
from a19_repack_rows import terms, parse_terms, CAP
from a20_separate import UNIT, verify_primal
from a27_modes_base import current
from a28_cut_display import visit, PROOF, RESULT
from a28_cut_branch import Memory, stream
from a28_cut_support import Support
from a28_tight import install
from campaign import table
from independent import hierarchy
from optimal import check
from pairs import crosses
from u29_exchange import A28, rows
from u29_return import audit, forced, conflict, signed

HUBS = (4010, 4389, 5685)
N = 502


def alternatives(g, ids, hub, literal):
    """Common clades conditional on each alternative at hub."""
    check(hub in ids, "missing event")
    if literal:
        def read(j):
            return [frozenset(g.a.decode(q)) for q in g.a.groups[j]]
        for option in read(hub):
            if option & g.c.ban or any(crosses(u, v) for u in g.fixed for v in option):
                continue
            need = g.fixed | option
            while True:
                keep = set(need)
                for j in ids:
                    ok = [q for q in read(j) if not q & g.c.ban and
                          not any(crosses(u, v) for u in need for v in q)]
                    if not ok:
                        break
                    keep.update(frozenset.intersection(*ok))
                else:
                    if keep == need:
                        yield need
                        break
                    if not any(crosses(u, v) for u in keep for v in keep):
                        need = frozenset(keep)
                        continue
                break
        return
    initial = g.closure(ids)
    if initial is None:
        return
    for option in g.options[hub]:
        need = initial | option
        while not need & g.a.kills(need):
            bad, add = g.a.kills(need), 0
            for j in ids:
                shared = -1
                for q in g.options[j]:
                    if not q & bad:
                        shared &= q
                        if not shared:
                            break
                if shared < 0:
                    break
                add |= shared
            else:
                if not add & ~need:
                    yield g.fixed | frozenset(g.a.decode(need))
                    break
                need |= add
                continue
            break


def certificate(g, target, ids, hub, i, j, log):
    p = g.b.proof
    full = (1 << p.n)-1
    bound = target[i]+target[j]+1

    @lru_cache(maxsize=256)
    def cmp(need):
        parts = hierarchy(p.n, sorted(need | {full}))
        a, b = [forced(parts, p.cols[k-1]) for k in (i, j)]
        total = a[0]+b[0]-p.floor[i]-p.floor[j]
        cross = conflict(a[1], b[1]) if total == bound-1 else None
        return total+int(bool(cross)), cross, a[0], b[0]

    def sufficient(which):
        return all(cmp(q)[0] >= bound for q in alternatives(g, which, hub, False))

    if not sufficient(ids):
        return None
    width = 1 << (len(ids).bit_length()-1)
    while width:
        for index in range(len(ids), 0, -width):
            keep = tuple(k for l, k in enumerate(ids) if k == hub or not index-width <= l < index)
            if keep != ids and sufficient(keep):
                ids = keep
        width //= 2
    exact = list(alternatives(g, ids, hub, True))
    check(set(exact) == set(alternatives(g, ids, hub, False)), "bit propagation disagrees")
    check(exact, "require a nonvacuous quartet")
    for k, need in enumerate(exact):
        value, cross, a, b = cmp(need)
        check(value >= bound, "inadequate case")
        parts = hierarchy(p.n, sorted(need | {full}))
        if cross:
            v, four = cross
            audit(parts, p.cols[i-1], v, four, a, 1)
            audit(parts, p.cols[j-1], v, four, b, 0)
        else:
            from a27_lift_follow import soft
            check(soft(parts, p.cols[i-1]) == a and soft(parts, p.cols[j-1]) == b, "wrong case price")
        log.append((hub, i, j, k, tags(need), a, b, f"{cross[0]:x}" if cross else "-",
                    ",".join(map(str, cross[1])) if cross else "-"))
    # Drop any slack premise by paying enough to cover the full loss of
    # its two-site conclusion. Individual site floors hold on the parent.
    base = sum(g.base[g.index[z]] for z in (i, j))
    check(base < bound, "already separated")
    rhs, body = bound, Counter([i, j])
    for ident in ids:
        row, lb = g.a.event(ident)
        rhs += (bound-base)*lb
        for z, w in row:
            body[z] += w*(bound-base)
    check(sum(target[z]*w for z, w in body.items()) == rhs-1, "weak feedback")
    return (hub, i, j, ",".join(map(str, ids)), len(exact), base, bound, terms(body), rhs)


def acquire(w, data, source, fit):
    w.mkdir(exist_ok=not fit)
    s = current(w, data)
    install(s.b)
    s.setup(N)
    g = Support(s)
    root = data/A28/"cuts"
    raw = next(r for r in rows(root/"bridge/points.tsv") if r["rank"] == str(N) and r["wave"] == "2")
    vector = parse_terms(raw["vector"])
    x = {i: vector.get(j, 0) for j, i in enumerate(s.b.copies)}
    ids = tuple(sorted(j for j, opts in g.options.items() if 0 not in opts and
                       sum(x[i]*c for i, c in g.a.event(j)[0]) == g.a.event(j)[1]))
    previous = [r for r in rows(root/"bridge/cuts.tsv") if int(r["rank"]) == N]
    extras = [(tuple(parse_terms(r["body"]).items()), int(r["rhs"])) for r in previous]
    check(len(extras) == 30 and len(ids) == 340, "changed A28 bridge")
    if not fit:
        check([g.replay(r) for r in previous] == extras, "unproved starting row")
    verify_primal(s.b, s.c, terms({i: UNIT*v for i, v in x.items() if v}),
                  [s.cuts[j] for j in sorted(s.active)]+extras)
    bills = [signed(r["residual"]) for r in rows(source/"witnesses.tsv")
             if int(r["rank"]) == N and r["bank"] == "bridge-2"]
    focus = [max(d, key=d.get) for d in bills]
    check(focus == [543]*3, "different largest physical mismatch")
    i = focus[0]
    cuts, log = [], []
    # Exploratory pairs, after screening single alternatives. Keep every
    # case of each hub, irrespective of how a concrete tree resolved it.
    for hub, js in zip(HUBS, ((304, 318, 321, 498), (321, 498, 603), (304, 321, 498, 603)), strict=True):
        for j in js:
            r = certificate(g, x, ids, hub, i, j, log)
            if r:
                cuts.append(r)
                print(*r, flush=True)
                row = tuple(parse_terms(r[-2]).items()), r[-1]
                if row not in extras:
                    extras.append(row)
    check(cuts, "did not separate bridge")
    fields = "hub i j tight cases base bound terms rhs"
    cases = "hub i j option need a b center quartet"
    def save(name, keys, records):
        path = w/name
        if fit:
            table(path, keys, records)
        else:
            check(rows(path) == [dict(zip(keys.split(), map(str, record), strict=True)) for record in records],
                  "changed "+name)
    save("u29-hub.tsv", fields, cuts)
    save("cases.tsv", cases, log)
    prior = Memory(root/"first/memory.tsv", None)
    proof = stream(w/"prices.tsv", PROOF, fit)
    points = stream(w/"point.tsv", "vector", fit)

    def capture(p, box, site, x):
        if fit:
            vector = terms({j: round(v) for j, v in enumerate(x) if round(v)})
            points.writerow((vector,))
        else:
            vector = next(points)["vector"]
        q = parse_terms(vector)
        check(all(j < len(box) for j in q) and all(a <= q.get(j, 0) <= b for j, (a, b) in enumerate(box)),
              "foreign point")
        check(all(sum(q.get(j, 0)*a for j, a in row) >= low for row, low in p.rows), "invalid return")
        check(s.b.base+sum(s.b.copies[i]*q.get(j, 0) for j, i in site.items()) <= CAP, "over cap")

    result = visit(N, s, g.model, prior, extras, 1023, fit, proof, terminal=capture)
    if not fit:
        check(next(proof, None) is None and next(points, None) is None, "unread branch")
    print(*result, flush=True)
    save("u29-hub-result.tsv", RESULT, [result])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("source", type=Path)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    acquire(args.out, args.data, args.source, args.fit)
