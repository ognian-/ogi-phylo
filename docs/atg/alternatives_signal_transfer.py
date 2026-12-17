"""Grade signed transfer and an exact candidate filter with immutable charts."""

import argparse
from pathlib import Path

import numpy as np

from alternatives_signal import (
    Panel,
    kernel,
    neighbors,
    order,
    read_rows,
    require,
    rooted,
    spectral,
    table,
    transfer,
    triplets,
)
from alternatives_signal_oracle import fingerprint, rosters

SELECTORS = ("aligned", "direct", "spectral", "shuffle", "upper", "perfect")


def perturbation(before, after, calc):
    """Superset of possibly changed exterior sites for each matched edge."""

    def walk(v, w, delta):
        for (u, c), (p, d) in zip((v, v[::-1]), (w, w[::-1]), strict=True):
            require(
                isinstance(u, str) == isinstance(p, str), "unequal positional scaffold"
            )
            if isinstance(u, str):
                continue
            yield delta
            yield delta
            r, a, _ = calc(c)
            s, b, _ = calc(d)
            yield from walk(u, p, delta | (r ^ s) | (a ^ b))

    return list(walk(before, after, 0))


def bounds(local, exterior, changed):
    """Allow any exterior state at marked sites, reuse known states elsewhere."""
    low = []
    high = []
    for (a, b, c, d), (r, m), z in zip(local, exterior, changed, strict=True):
        known = (((a & m) | (b & r)) & ~z).bit_count() - (
            ((c & m) | (d & r)) & ~z
        ).bit_count()
        low.append(known - ((c | d) & z).bit_count())
        high.append(known + ((a | b) & z).bit_count())
    return np.array(low), np.array(high)


def predictions(panel, source, other, code, base, ext):
    local, _ = triplets(other, panel.g)
    direct = transfer(local, ext)
    op = kernel(local, len(panel.x["reference"]))
    rng = np.random.default_rng(788039 + 256 * int(panel.case.split("-")[1]) + code)
    perm = rng.permutation(len(base))
    delta = perturbation(source, other, panel.g.calc)
    low, high = bounds(local, ext, delta)
    return {
        "aligned": base,
        "direct": direct,
        "spectral": spectral(base, direct, op),
        "shuffle": spectral(base, direct, op[perm][:, perm]),
        "upper": high,
    }, low


def grade(panel, menu):
    cohort = panel.aligned()
    g = panel.g
    (_, w), others = cohort[0], cohort[1:]
    pulses, ext = triplets(w, g, True)
    base = transfer(pulses, ext)
    orig = list(neighbors(w))
    costs = [g.score(t) for t in orig]
    require(np.array_equal(panel.price - np.array(costs), base), "incumbent gains")
    seed = min(range(52), key=lambda j: (costs[j], j))
    if costs[seed] < panel.price:
        initial = (costs[seed], panel.price, 0, seed)
    else:
        initial = (panel.price, panel.price, 0, 0)
    old = {rooted(t) for t, v in zip(orig, costs, strict=True) if v < panel.price}
    rank = order(base)
    prep = []
    diagnostics = []
    for index, (code, t) in enumerate(others, 1):
        parent = g.score(t)
        scores, low = predictions(panel, w, t, code, base, ext)
        trees = list(neighbors(t))
        truth = parent - np.array([g.score(y) for y in trees])
        upper = scores["upper"]
        require(np.all((low <= truth) & (truth <= upper)), "exterior bound failure")
        exact = transfer(*triplets(t, g, True))
        require(np.array_equal(exact, truth), "quartet disagreement")
        scores["perfect"] = truth
        outputs = {rule: order(v) for rule, v in scores.items()}
        strict = truth > parent - panel.price
        battle = truth > parent - initial[0]
        lowgain = base <= 1
        strict_keys = {j: rooted(trees[j]) for j in np.flatnonzero(strict)}
        outside = np.ones(len(base), bool)
        outside[rank[:4]] = False
        diagnostics.append(
            dict(
                case=panel.case,
                code=code,
                gap=parent - panel.price,
                count=len(base),
                strict=int(strict.sum()),
                wins=int(battle.sum()),
                low=int((strict & lowgain).sum()),
                rev=int((strict & (base <= 0)).sum()),
                weak_win=int((battle & lowgain).sum()),
                rev_win=int((battle & (base <= 0)).sum()),
                missed=int((battle & outside).sum()),
                stable=int((low == upper).sum()),
                unresolved=int(((low != upper) & (upper > parent - initial[0])).sum()),
                possible=int((upper > parent - initial[0]).sum()),
                **{
                    k + "_square": round(float(np.sum((v - truth) ** 2)), 8)
                    for k, v in scores.items()
                },
            )
        )
        prep.append((index, parent, outputs, truth, strict_keys, low, upper, trees))
    rows = []
    for slack in (2, 4, 999):
        eligible = [r for r in prep if r[1] - panel.price <= slack]
        for k in (1, 2, 4, 52):
            for rule in SELECTORS if k != 52 else ("all",):
                best = initial
                chosen = orig[seed] if initial[0] < panel.price else w
                novel = set()
                weak = set()
                reversal = set()
                for index, parent, out, truth, keys, low, upper, trees in eligible:
                    js = out[rule][:k] if k != 52 else range(52)
                    for j in js:
                        if j not in keys:
                            continue
                        topo = keys[j]
                        if topo not in old:
                            novel.add(topo)
                            if base[j] <= 1:
                                weak.add(topo)
                            if base[j] <= 0:
                                reversal.add(topo)
                        record = (int(parent - truth[j]), parent, index, j)
                        if record < best:
                            best, chosen = record, trees[j]
                row = {
                    "case": panel.case,
                    "slack": slack,
                    "k": k,
                    "method": rule,
                    "eligible": len(eligible) + 1,
                    "queries": 52 + k * len(eligible),
                    "initial": initial[0],
                    "price": best[0],
                    "saving": initial[0] - best[0],
                    "source": best[1],
                    "code": cohort[best[2]][0],
                    "position": best[3],
                    "topology": fingerprint(chosen),
                    "novel": len(novel),
                    "low": len(weak),
                    "rev": len(reversal),
                }
                if menu and rule == "spectral" and k == 4 and slack == 4:
                    require(
                        all(
                            int(menu[a]) == row[b]
                            for a, b in [
                                ("price", "price"),
                                ("parent", "source"),
                                ("parent_code", "code"),
                                ("position", "position"),
                                ("queries", "queries"),
                            ]
                        ),
                        "changed frozen nominee",
                    )
                rows.append(row)
        optimum = min(r["price"] for r in rows if r["slack"] == slack)
        # Reconstruct the winner using only unresolved optimistic candidates.
        # Full-grid prices above are validation labels only.
        lower = initial[0]
        unknown = []
        for i, p, _, _, _, lo, hi, trees in eligible:
            lower = min(lower, int(p - max(lo)))
            for j in np.flatnonzero(lo != hi):
                unknown.append((int(p - hi[j]), i, j, trees[j]))
        checks = 0
        for floor, _, _, tree in sorted(unknown):
            if floor >= lower:
                break
            checks += 1
            lower = min(lower, g.score(tree))
        require(lower == optimum, "safe screen missed global winner")
        rows[-1]["winner_checks"] = checks
    return rows, diagnostics


def run(root, check):
    path = root / "signal"
    offers = {r["case"]: r for r in read_rows(path / "menu.tsv")}
    for label, seed, roster in rosters(root):
        trials = []
        diagnostics = []
        for i, r in enumerate(roster):
            rows, assess = grade(
                Panel(r, seed), offers[r["case"]] if label == "fresh" else None
            )
            diagnostics.extend(assess)
            trials.extend(rows)
            if (i + 1) % 16 == 0:
                print(label, i + 1, flush=True)
        for tag, data in [("transfer", trials), ("positions", diagnostics)]:
            file = path / f"{tag}-{label}.tsv"
            table(file, data, check=check or file.exists())
        for s in [2, 4, 999]:
            for method in [*SELECTORS, "all"]:
                values = [
                    a
                    for a in trials
                    if a["slack"] == s and a["method"] == method and a["k"] in (4, 52)
                ]
                print(
                    label,
                    s,
                    method,
                    *[
                        sum(v.get(k, 0) for v in values)
                        for k in (
                            "queries",
                            "price",
                            "saving",
                            "novel",
                            "low",
                            "rev",
                            "winner_checks",
                        )
                    ],
                    flush=True,
                )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
