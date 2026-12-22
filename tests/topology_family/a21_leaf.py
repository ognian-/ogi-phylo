"""Look for a complete-pair feasible point inside each successful integer proof tree."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, CAP, Conditions, DEN, parse_terms
from a20_allpairs import key, violated
from a20_continue import excluded
from a20_crossprice import Atlas
from a20_separate import UNIT, primal, verify_primal
from a21_continue import WAVE
from a21_integral import STEP, Search, bounds, relief, split_box
from a21_support import inequality, prove


def contains(box, point):
    return all(lo*UNIT <= point.get(i, 0) <= hi*UNIT for i, (lo, hi) in box.items())


def leaves(proof, box):
    todo = {"0": box}
    result = {}
    for r in proof:
        path = r["branch"]
        domain = todo.pop(path)
        if int(r["strict"]):
            result[path] = domain
        else:
            todo[path+"L"], todo[path+"R"] = split_box(domain, int(r["split"]), int(r["through"]))
    check(result and not todo, "unclosed proof")
    return result


def search(atlas, c, choices, rows):
    b = atlas.b
    model = Search(b, rows, bounds(b, c))
    f = model.f
    extra = []
    for branch, domain in choices.items():
        for _ in range(16):
            _, _, _, num, strict, packing = model.choose(domain, True)
            if strict:
                edges = ";".join(f"{i},{j}" for i, j in extra) or "-"
                yield branch, edges, packing, num, "-"
                break
            point = dict(zip(f.sites, f.h.getSolution().col_value, strict=True))
            w = primal(b, c, point, b.rows+rows[len(b.rows):])
            check(w != "-", "inconclusive price")
            v = verify_primal(b, c, w)
            check(contains(domain, v), "rounded point outside branch")
            new = violated(atlas, c, v)
            if not new:
                yield branch, "-", "-", 0, w
                return
            extra.extend(new)
            add = [inequality(atlas, (i, 1, (j,))) for i, j in new]
            rows.extend(add)
            f.add(add)
        else:
            raise AssertionError("unresolved pair search")


def run(root, data, fit):
    pin(root/"leaves-10.tsv", WAVE)
    panel = ledger(root, 10)
    keys = sorted(excluded(root/"integer-excluded.tsv"))
    traces = {k: [] for k in keys}
    for r in records(root/"integer-prices.tsv", STEP.split()):
        if key(r) in traces:
            traces[key(r)].append(r)
    atlas = Atlas(Bank(data))
    path = root/"leaf-points.tsv"
    fields = "box piece path branch edges packing numerator witness"
    rows = []
    if not fit:
        reader = records(path, fields.split())
    for k in keys:
        b = atlas.b
        c = Conditions(b, *panel[k][:2])
        c.strengthen()
        targets = leaves(traces[k], bounds(b, c))
        original = [(body, rhs+int(j in c.raised)) for j, (body, rhs) in enumerate(b.rows)]
        if fit:
            for leaf in search(atlas, c, targets, original):
                rows.append((*k, *leaf))
                print(k, leaf[0], leaf[3], flush=True)
        else:
            for n, (branch, domain) in enumerate(targets.items()):
                r = next(reader)
                check(key(r) == k and r["branch"] == branch, "unknown integer leaf")
                if r["witness"] != "-":
                    check(r["packing"] == r["edges"] == "-" and r["numerator"] == "0", "extra price")
                    point = verify_primal(b, c, r["witness"])
                    check(contains(domain, point) and not violated(atlas, c, point),
                          "outside leaf or violated pair")
                    score = UNIT*b.base+sum(b.copies[i]*x for i, x in point.items())
                    rows.append((*k, len(targets), n, branch, score, UNIT))
                    break
                extra = []
                for item in r["edges"].split(";") if r["edges"] != "-" else ():
                    i, j = map(int, item.split(","))
                    extra.append((i, 1, (j,)))
                prices = parse_terms(r["packing"])
                cuts = [inequality(atlas, spec) for spec in extra]
                for j in prices:
                    if j >= len(original):
                        prove(atlas, c, extra[j-len(original)])
                value = relief(b, original+cuts, domain, prices)
                check(value == int(r["numerator"]) and value > CAP*DEN, "invalid pair-only exclusion")
            else:
                rows.append((*k, len(targets), len(targets), "-", "-", "-"))
    if fit:
        table(path, fields, rows)
    else:
        check(next(reader, None) is None, "foreign leaf")
        table(root/"d10-integer-leaves.tsv", "box piece path strict_leaves pair_closed_prefix "
              "pair_feasible_branch score denominator", rows)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.fit)
