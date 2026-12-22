"""Price incompatible events on demand, with an exact weak-side witness when available."""
import argparse
from collections import Counter, defaultdict
from itertools import chain, combinations
from math import ceil
from pathlib import Path

from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, canonical, parse_terms, terms
from a20_crossprice import Atlas

PANEL = 48
STAGES = ("control", "pairs", "triangles")
FIELDS = ("box piece path method generated tested pivots numerator denominator strict "
          "packing clauses witness")
UNIT = 10**9


def primal(b, cond, point, rows):
    """Round up a numerical point. Unresolved boundary cases get no credit."""
    values = {i: max(cond.paid.get(i, 0), ceil(UNIT*x-1e-4))
              for i, x in point.items() if i not in cond.perfect}
    for j, (body, rhs) in enumerate(rows):
        deficit = UNIT*(rhs + int(j in cond.raised)) - sum(c*values.get(i, 0) for i, c in body)
        if deficit > 0:
            values[next(i for i, c in body if c and i in values)] += deficit
    if sum(values[i]*b.copies[i] for i in values) > UNIT*(CAP-b.base):
        return "-"
    return terms({i: x for i, x in values.items() if x})


def verify_primal(b, cond, witness, cuts=()):
    """Check all columns and every inequality, even those with zero price."""
    check(witness != "-", "missing feasibility witness")
    v = parse_terms(witness)
    check(v.keys() <= b.copies.keys() and v.keys().isdisjoint(cond.perfect), "foreign expense")
    check(all(v.get(i, 0) >= UNIT*lb for i, lb in cond.paid.items()), "unpaid unary")
    check(sum(b.copies[i]*x for i, x in v.items()) <= UNIT*(CAP-b.base), "excessive cost")
    check(all(sum(v.get(i, 0)*c for i, c in body) >= UNIT*(rhs+int(j in cond.raised))
              for j, (body, rhs) in enumerate(chain(b.rows, cuts))), "unsatisfied row")
    return v


def cut(atlas, events):
    coeff = Counter()
    floor = len(events)-1  # At most one event attains its floor.
    for j in events:
        body, rhs = atlas.event(j)
        coeff.update(dict(body))
        floor += rhs
    return canonical(coeff), floor


def triangles(edges):
    adj = defaultdict(set)
    for i, j in edges:
        adj[i].add(j)
    return [(i, j, k) for i, j in edges for k in sorted(adj[i] & adj[j])]


def price(atlas, panel, root):
    from a19_repack_fit import Fit
    receipts = []
    b = atlas.b
    for k, key in enumerate(panel, 1):
        need, ban = panel[key][:2]
        cond = Conditions(b, need, ban)
        cond.strengthen()
        f = Fit(b, "trees")
        catalog = []
        visits = atlas.visits
        for stage in STAGES:
            num, den, weights = f.fit(cond)
            strict = num > CAP*den
            witness = "-" if strict else primal(b, cond, f.point, f.rows)
            clauses = ";".join(",".join(map(str, ids)) for ids in catalog) or "-"
            receipts.append((*key, stage, len(catalog), atlas.visits-visits, f.moves,
                             num, den, int(strict), terms(weights), clauses, witness))
            if strict or stage == STAGES[-1]:
                break
            if stage == "control":
                # Keep near-tight edges too, even if a single pair is not violated.
                edges = atlas.select(cond, f.point, 1.3)
                more = edges
            else:
                more = triangles(edges)
            if more:
                f.add([cut(atlas, x) for x in more])
                catalog.extend(more)
        print(k, key, stage, num/den, len(catalog), flush=True)
    table(root / "separation.tsv", FIELDS, receipts)


def audit(atlas, panel, root):
    b = atlas.b
    receipts = records(root / "separation.tsv", FIELDS.split())
    exclusions = set()
    counts = defaultdict(Counter)
    for key, (need, ban, mass, _) in panel.items():
        cond = Conditions(b, need, ban)
        cond.strengthen()
        previous = []
        feasible = False
        for step, stage in enumerate(STAGES):
            r = next(receipts)
            check(list(r.values())[:4] == list(map(str, (*key, stage))), "wrong case")
            ids = [] if r["clauses"] == "-" else [
                tuple(map(int, x.split(","))) for x in r["clauses"].split(";")]
            check(len(set(ids)) == len(ids) == int(r["generated"]) and
                  ids[:len(previous)] == previous, "non-nested catalog")
            for event in ids[len(previous):]:
                check(len(event) == step+1 and step and event == tuple(sorted(set(event))) and
                      set(event) <= atlas.groups.keys(), "wrong event")
            if step == 2:
                check(ids == previous + triangles(previous), "wrong triangles")
            previous = ids
            cuts = [cut(atlas, x) for x in ids]
            # Only positive multipliers matter. Check their literal incompatibilities
            # from clade sets. The weaker primal uses all generated rows, including zeros.
            for j in parse_terms(r["packing"]):
                if j >= len(b.rows):
                    check(j-len(b.rows) < len(ids) and
                          all(atlas.conflict(cond, *edge)
                              for edge in combinations(ids[j-len(b.rows)], 2)), "unlicensed clique")
            strict = verify(b, cond, r, len(b.rows), cuts)
            record = counts[stage]
            record.update(tried=1, strict=int(strict), necessary=int(strict and feasible),
                          priced=int(r["generated"]), pivots=int(r["pivots"]))
            if strict:
                check(r["witness"] == "-", "inconsistent certificates")
                exclusions.add(key)
                record["removed"] += mass
                break
            feasible = r["witness"] != "-"
            if feasible:
                verify_primal(b, cond, r["witness"], cuts)
    check(next(receipts, None) is None, "foreign adaptive result")
    columns = "tried priced pivots strict necessary removed"
    table(root / "d10-separate.tsv", "stage "+columns,
          ((m, *(counts[m][k] for k in columns.split())) for m in STAGES))
    table(root / "excluded.tsv", "box piece path", sorted(exclusions))
    print("adaptive exclusions", len(exclusions), len(panel))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    source = args.work.parent / "forecast"
    pin(source / "leaves-probe.tsv", "1b21d369491d018b325e4a0f9325ea695c9f53bf5decdb512fd0d286de24d679")
    probe = ledger(source, "probe")
    panel = {k: probe[k] for k in sorted(probe, key=lambda x: (-probe[x][2], x))[:PANEL]}
    (audit if args.verify else price)(Atlas(Bank(args.data)), panel, args.work)


if __name__ == "__main__":
    main()
