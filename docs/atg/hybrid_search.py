"""Generate mixed proposals. The separate hybrid.py checker needs no numerical solver."""

import argparse
import json
import subprocess
from collections import Counter, defaultdict
from fractions import Fraction as Q
from io import StringIO
from itertools import combinations
from math import ceil
from pathlib import Path
from resource import RUSAGE_CHILDREN, getrusage
from time import process_time

import hybrid
import numpy as np
from hybrid import ARCHIVE, HERE, PANEL, Ledger
from scipy.optimize import linprog
from scipy.sparse import coo_matrix


def rational_basis(rows, masses):
    """Recover an exact basic solution from the active constraints of a numerical LP."""
    active = defaultdict(dict)
    for i, x in enumerate(masses):
        for v, c in rows[x][0].items():
            active[v][i] = Q(c)
    approx = list(masses.values())
    tight = [
        (row, Q(int(type(v) is int)))
        for v, row in active.items()
        if abs(sum(approx[j] * float(c) for j, c in row.items()) - int(type(v) is int))
        < 1e-7
    ]
    pivots = {}
    for row, rhs in sorted(tight, key=lambda item: len(item[0])):
        while row:
            p = min(row)
            a = row.pop(p)
            if p not in pivots:
                pivots[p] = ({k: c / a for k, c in row.items()}, rhs / a)
                break
            other, target = pivots[p]
            rhs -= a * target
            for k, c in other.items():
                tmp = row.get(k, 0) - a * c
                if tmp:
                    row[k] = tmp
                else:
                    row.pop(k, None)
        if len(pivots) == len(masses):
            break
    if len(pivots) != len(masses):
        return None
    values = {}
    for i in reversed(range(len(masses))):
        row, rhs = pivots[i]
        values[i] = rhs - sum(c * values[j] for j, c in row.items())
    if min(values.values()) <= 0:
        return None
    return {t: values[i] for i, t in enumerate(masses)}


def propose(ledger, rows):
    """Solve the packing relaxation and get primal occurrence prices for separation."""
    ids = {}
    data = []
    objective = []
    for i, (row, debit) in enumerate(rows.values()):
        data.extend(
            (ids.setdefault(key, len(ids)), i, float(c)) for key, c in row.items()
        )
        objective.append(-float(debit))
    rr, cc, vv = zip(*data)
    a = coo_matrix((vv, (rr, cc)), shape=(len(ids), len(rows))).tocsr()
    b = np.array([int(type(x) is int) for x in ids])
    res = linprog(objective, a, b, method="highs-ds")
    assert res.success
    keys = {t: x for t, x in zip(rows, res.x, strict=True) if x > 1e-10}
    exact = rational_basis(rows, keys)
    if exact:
        z = hybrid.exact(
            ledger.base, {t: (*rows[t], mass) for t, mass in exact.items()}
        )[0]
        return z, exact, {key: -res.ineqlin.marginals[j] for key, j in ids.items()}
    loads = Counter()
    masses = {}
    # Native rows and bridges precede all localized rows. Only a bridge
    # supplies negative coefficients. Clip later demands to actual capacity.
    for t, x in zip(rows, res.x, strict=True):
        if x <= 1e-10:
            continue
        row, _ = rows[t]
        m = Q(float(x)).limit_denominator(10000)
        m = min(
            m, *(Q(int(type(k) is int) - loads[k], c) for k, c in row.items() if c > 0)
        )
        assert m >= 0
        if m:
            masses[t] = m
            for k, c in row.items():
                loads[k] += m * c
    # Keep compact fixed denominators if component denominators disagree.
    if any(v.denominator > 10000 for v in loads.values() if isinstance(v, Q)):
        loads.clear()
        for t in list(masses):
            m = Q(int(masses[t] * 10**7), 10**7)
            row, _ = rows[t]
            m = min(
                m,
                *(
                    Q(int(type(k) is int) - loads[k], c)
                    for k, c in row.items()
                    if c > 0
                ),
            )
            if m:
                masses[t] = m
                for k, c in row.items():
                    loads[k] += m * c
            else:
                del masses[t]
    z = hybrid.exact(ledger.base, {t: (*rows[t], mass) for t, mass in masses.items()})[
        0
    ]
    return z, masses, {key: -res.ineqlin.marginals[j] for key, j in ids.items()}


def seed(ledger):
    records = json.loads((HERE / "incidence-cuts.json").read_text())
    rows = ledger.rows.copy()
    for _, _, debit, evidence in records[ledger.name]["terms"]:
        if type(evidence) is int:
            continue
        support = ledger.localized(evidence, debit)
        rows["m", support] = dict.fromkeys(support, 1), debit
    return rows


def separate(cols, blocks, cost):
    """Search binary null vectors in cheap-first tuple order. Group shared supports."""
    codes = [cols[i][0] for i in blocks]
    prices = [[cost[i, j] for j in range(len(cols[i][1]))] for i in blocks]
    indicators = []
    start = 0
    for row in prices:
        indicators.append([1 << (start + j) for j in range(len(row))])
        start += len(row)
    tuples = sorted(set(zip(*codes, strict=True)))
    if len(tuples) < 4:
        return

    def wt(vals):
        return sum(prices[i][g] for i, g in vals)

    tuples.sort(key=lambda t: sum(p[g] for p, g in zip(prices, t, strict=True)))
    pivots = {}
    dep = []
    for j, t in enumerate(tuples):
        v = sum(p[g] for p, g in zip(indicators, t, strict=True))
        u = 1 << j
        while v:
            k = v.bit_length()
            if k not in pivots:
                pivots[k] = (v, u)
                break
            a, b = pivots[k]
            v ^= a
            u ^= b
        else:
            support = set()
            while u:
                x = u & -u
                u ^= x
                support.update(enumerate(tuples[x.bit_length() - 1]))
            dep.append(support)

    def emit(s, k):
        return tuple(sorted((blocks[i], g) for i, g in s)), k

    for s in dep:
        if wt(s) < 1 - 1e-6:
            yield emit(s, 1)
    if len(dep) < 2:
        return
    allrows = set.union(*dep)
    if wt(allrows) < len(dep) - 1e-6:
        yield emit(allrows, len(dep))
    cheap = [s for s in dep if wt(s) <= 1 + 1e-6]
    if cheap and len(cheap) < len(dep):
        x = set.union(*cheap)
        if wt(x) < len(cheap) - 1e-6:
            yield emit(x, len(cheap))
    # Drop a circuit when the labels exclusive to it cost more than one.
    use = Counter(v for s in dep for v in s)
    while len(dep) > 1:
        u, s = max(
            ((sum(prices[i][g] for i, g in s if use[i, g] == 1), s) for s in dep),
            key=lambda t: t[0],
        )
        if u < 1 + 1e-6:
            break
        dep.remove(s)
        use.subtract(s)
    if len(dep) > 1:
        x = set.union(*dep)
        if wt(x) < len(dep) - 1e-6:
            yield emit(x, len(dep))


def encode(ledger, rows, masses, total):
    def describe(key):
        kind, idx = key
        if kind == "m":
            groups = defaultdict(list)
            for i, j in idx:
                groups[i].append(ledger.representatives[i][j])
            idx = [list(groups.items()), rows[key][1]]
        if kind == "g":
            p, ingredients = idx
            idx = [p, [[*describe(k), m] for k, m in ingredients]]
        return kind, idx

    terms = [[*describe(k), m.numerator, m.denominator] for k, m in masses.items()]
    result = {"total": str(total), "terms": terms}
    assert hybrid.exact(ledger.base, ledger.decode(result["terms"]))[0] == total
    return result


def fast(ledger, choices, prices, helper):
    f = StringIO()
    print(len(ledger.cols[0][0]), len(ledger.cols), file=f)
    for i, (labels, masks) in enumerate(ledger.cols):
        print(
            len(masks),
            *labels,
            *(float(prices[i, j]) for j in range(len(masks))),
            file=f,
        )
    print(len(choices), file=f)
    for group in choices:
        print(len(group), *group, file=f)
    result = subprocess.run(
        [helper], input=f.getvalue(), text=True, capture_output=True, check=True
    )
    for line in result.stdout.splitlines():
        debit, *tokens = map(int, line.split())
        yield tuple(sorted(zip(tokens[::2], tokens[1::2], strict=True))), debit


def cpu():
    usage = getrusage(RUSAGE_CHILDREN)
    return process_time() + usage.ru_stime + usage.ru_utime


def search(ledger, passes, helper=None, checkpoint=None):
    start = cpu()
    rows = seed(ledger)
    priority = Counter()
    for (i, j), v in ledger.pairs.items():
        priority[i] += v
        priority[j] += v
    pool = sorted(
        range(len(ledger.cols)),
        key=lambda i: (-priority[i], -len(ledger.cols[i][1]), i),
    )
    z, masses, prices = propose(ledger, rows)
    print(
        ledger.name,
        0,
        len(rows),
        z,
        ceil(z),
        f"{cpu() - start:.2f}",
        flush=True,
    )
    for it in range(passes):
        choices = list(ledger.pairs)
        if helper:
            width = [30, 40, 50, 62, 75, 90, 105, 121][min(7, it)]
            choices += list(combinations(sorted(pool[:width]), 3))
            if it >= 2:
                choices += list(
                    combinations(sorted(pool[: min(20 + 3 * (it - 2), 32)]), 4)
                )
            offers = fast(ledger, choices, prices, helper)
        else:
            choices += list(combinations(sorted(pool[: min(30 + 5 * it, 50)]), 3))
            offers = (
                offer
                for group in choices
                for offer in separate(ledger.cols, group, prices)
            )
        for support, n in offers:
            if ("m", support) not in rows or rows["m", support][1] < n:
                rows["m", support] = dict.fromkeys(support, 1), n
        z, masses, prices = propose(ledger, rows)
        print(
            ledger.name,
            it + 1,
            len(rows),
            z,
            ceil(z),
            f"{cpu() - start:.2f}",
            flush=True,
        )
        if checkpoint:
            filename = checkpoint / f"{ledger.name}.{it + 1}.json"
            with filename.open("x") as out:
                json.dump(
                    {ledger.name: encode(ledger, rows, masses, z)},
                    out,
                    separators=(",", ":"),
                )
                out.write("\n")
    return encode(ledger, rows, masses, z)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--passes", type=int)
    parser.add_argument("--helper", type=Path)
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("names", nargs="*")
    args = parser.parse_args()
    print("case pass row_count exact ceil cpu_s")
    result = {}
    for name in args.names or PANEL:
        passes = (
            args.passes
            if args.passes is not None
            else {"d3": 6, "d4": 6, "d1": 3}.get(name, 0)
        )
        result[name] = search(
            Ledger(name, args.archive), passes, args.helper, args.checkpoint
        )
    with args.out.open("x") as f:
        json.dump(result, f, separators=(",", ":"))
        f.write("\n")


if __name__ == "__main__":
    main()
