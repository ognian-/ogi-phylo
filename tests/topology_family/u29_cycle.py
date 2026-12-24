"""Follow the new rank 502 terminal until a capped separator misses.

At most four additional pricing rounds. The display model, the previous
41 inequalities and the original signed parent are independent of these
new proposals. No failed test contracts a branch.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a19_repack_rows import terms, parse_terms, CAP
from a20_separate import UNIT, verify_primal
from a27_modes_base import current
from a28_cut_branch import Memory, stream
from a28_cut_support import Support, CUT
from a28_cut_display import visit, PROOF, RESULT
from a28_tight import install
from campaign import table
from optimal import check
from u29_exchange import A28, rows
from u29_hub import alternatives, certificate, N
from u29_return import inspect, signed

LIMIT = 4


def propose(g, ids, x, order):
    """Probe common displays, then the short remaining disjunctions.
    Retain one hub which has a single common separating inequality.
    """
    initial = g.closure(ids)
    fixed = g.fixed | frozenset(g.a.decode(initial))
    status = {}
    def hits(q):
        if q not in status:
            scores, rights, _ = inspect(g, q)
            status[q] = {(i, j) for i, j in rights if scores[i]+scores[j] >= x[i]+x[j]}
        return status[q]
    common = hits(fixed)
    dead = g.a.kills(initial)
    groups = {}
    for j in ids:
        opts = tuple(sorted(set(o & ~initial for o in g.options[j] if not o & dead)))
        if 0 not in opts and len(opts) <= 8:
            groups.setdefault(opts, j)
    baseline = min(ids, key=lambda j: len(g.options[j]))
    targets = ([baseline] if common else []) + [
        j for k, j in sorted(groups.items(), key=lambda item: (len(item[0]), item[1]))][:12]
    for j in targets:
        useful = None
        for need in alternatives(g, ids, j, False):
            p = hits(need)
            useful = p if useful is None else useful & p
            if not useful:
                break
        if useful:
            sorted_pairs = sorted(useful, key=lambda z: (-sum(order[k] for k in z), z))
            return [(j, *z) for z in sorted_pairs[:3]]
    return []


def run(w, data, src, fit):
    w.mkdir(exist_ok=not fit)
    s = current(w, data)
    install(s.b)
    s.setup(N)
    g = Support(s)
    root = data/A28/"cuts"
    prior = Memory(root/"first/memory.tsv", None)
    old = [r for r in rows(root/"bridge/cuts.tsv") if int(r["rank"]) == N]
    extras = [(tuple(parse_terms(r["body"]).items()), int(r["rhs"])) for r in old]
    extras.extend((tuple(parse_terms(r["terms"]).items()), int(r["rhs"])) for r in rows(src/"hub/u29-hub.tsv"))
    check(len(extras) == 41, "expected previous proof")
    paid = Counter()
    for r in rows(src/"transfer/witnesses.tsv"):
        if int(r["rank"]) == N and r["bank"] == "bridge-2":
            paid.update({j: max(0, v) for j, v in signed(r["residual"]).items()})
    candidate = rows(src/"hub/point.tsv")[0]["vector"]
    history, results, steps, details = [], [], [], []
    proof = stream(w/"prices.tsv", PROOF, fit)
    endpoints = stream(w/"points.tsv", "wave vector", fit)
    for wave in range(1, LIMIT+1):
        point = parse_terms(candidate)
        x = {i: point.get(j, 0) for j, i in enumerate(s.b.copies)}
        raw = {i: v*UNIT for i, v in x.items() if v}
        verify_primal(s.b, s.c, terms(raw), [s.cuts[j] for j in sorted(s.active)]+extras)
        ids = tuple(sorted(j for j, opts in g.options.items() if 0 not in opts and
                           sum(x[i]*c for i, c in g.a.event(j)[0]) == g.a.event(j)[1]))
        start = len(extras)
        proposals = []
        for q, tag in g.discover(raw):
            if sum(x[i]*v for i, v in q[0]) < q[1] and q not in extras:
                row = (N, wave, *tag)
                check(g.replay(dict(zip(CUT.split(), map(str, row), strict=True))) == q, "invalid support")
                extras.append(q)
                history.append(row)
        before = len(extras)
        if start == before:
            proposals = propose(g, ids, x, paid)
            for hub, i, j in proposals:
                log = []
                z = certificate(g, x, ids, hub, i, j, log)
                check(z, "unconfirmed quartet")
                details.extend((wave, *r) for r in log)
                steps.append((wave, *z))
                q = tuple(parse_terms(z[-2]).items()), z[-1]
                if q not in extras:
                    extras.append(q)
        print(wave, "prior", start, "unary", before-start, "hub", len(extras)-before, flush=True)
        if len(extras) == start:
            break

        terminal = []
        def capture(p, box, site, x):
            if fit:
                raw = terms({j: round(v) for j, v in enumerate(x) if round(v)})
                endpoints.writerow((wave, raw))
            else:
                r = next(endpoints)
                check(wave == int(r["wave"]), "wrong wave")
                raw = r["vector"]
            q = parse_terms(raw)
            check(all(j < len(box) for j in q) and all(a <= q.get(j, 0) <= b for j, (a, b) in enumerate(box)),
                  "foreign point")
            check(all(sum(q.get(j, 0)*a for j, a in row) >= low for row, low in p.rows), "invalid return")
            check(s.b.base+sum(s.b.copies[i]*q.get(j, 0) for j, i in site.items()) <= CAP, "over cap")
            terminal.append(raw)
        result = visit(N, s, g.model, prior, extras, 1023, fit, proof, terminal=capture)
        print(*result, flush=True)
        results.append((wave, before-start, len(extras)-before, *result))
        if not terminal:
            break
        candidate, = terminal
    if not fit:
        check(next(proof, None) is None and next(endpoints, None) is None, "unused history")
    for path, fields, records in (
            ("support", CUT, history),
            ("quartets", "wave hub i j tight cases base bound terms rhs", steps),
            ("cases", "wave hub i j option need a b center quartet", details),
            ("u29-cycle", "wave unary quartet "+RESULT, results)):
        dest = w/(path+".tsv")
        if fit:
            table(dest, fields, records)
        else:
            check(rows(dest) == [dict(zip(fields.split(), map(str, r), strict=True)) for r in records],
                  "changed "+path)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("src", type=Path)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.out, args.data, args.src, args.fit)
