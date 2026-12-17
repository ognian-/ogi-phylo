"""Match physical parent genomes on fixed complementary triplet donors."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

import numpy as np

from active_temporal_profiles import Frontier
from foundry_policy import (
    SEED,
    Blocks,
    Chart,
    Landscape,
    binary,
    digest,
    encode_source,
    ft,
    native,
    read_rows,
    require,
    rights,
    rooted,
    snapshot,
    table,
)

RULES = ("natural", "ties", "shared", "reference", "oracle")


def scaffold(x, graph):
    tips = ft.tree(x, 0, 0)
    resolved = binary(tips, graph.calc)
    if resolved is None:
        current = list(range(len(tips)))
        while len(current) > 1:
            current.append((current.pop(0), current.pop(0)))
        return current[0]
    by_clade = {rooted(t): i for i, t in enumerate(tips)}

    def collapse(t):
        if rooted(t) in by_clade:
            return by_clade[rooted(t)]
        return tuple(map(collapse, t))

    return collapse(resolved)


def layout(s, star):
    if isinstance(s, int):
        return star[s]
    return tuple(layout(c, star) for c in s)


def lift(y, w):
    return np.minimum(y, y.min(axis=1, keepdims=True) + w)


def pair_assignment(x, scheme, stars, mode):
    """Minimize per-site costs, optionally identifying the scaffold in both trees."""
    bases = np.array(list(b"ACGT"), dtype=np.uint8)

    def decode(s):
        return (np.frombuffer(s.encode(), dtype=np.uint8)[:, None] == bases).argmax(
            axis=1
        )

    ref = decode(x["reference"])
    col = np.arange(len(ref))
    trees = [layout(scheme, star) for star in stars]
    rows = {}

    def cost(u):
        if u not in rows:
            if isinstance(u, str):
                y = (decode(x["leaves"][u])[:, None] != np.arange(4)[None, :]).astype(
                    np.int32
                ) * 1000
            else:
                y = sum(cost(c) for c in u)
            rows[u] = y
        return lift(rows[u], 1)

    free = [int(cost(tree)[col, ref].sum()) for tree in trees]
    shared = {}

    def paired(s, a, b):
        if isinstance(s, int):
            return cost(a) + cost(b)
        row = sum(paired(k, u, v) for k, u, v in zip(s, a, b, strict=True))
        shared[s] = row
        return lift(row, 2)

    joint = int(paired(scheme, *trees)[col, ref].sum())
    states = [{}, {}]

    def pick(y, parent, w):
        return np.where(y[col, parent] <= y.min(axis=1) + w, parent, y.argmin(axis=1))

    def inside(t, parent, i):
        state = pick(rows[t], parent, 1)
        states[i][t] = state.tolist()
        if not isinstance(t, str):
            for c in t:
                inside(c, state, i)

    def visit(s, a, b, p, q):
        if isinstance(s, int):
            inside(a, p, 0)
            inside(b, q, 1)
            return
        if mode == "shared":
            require(np.array_equal(p, q), "different shared parents")
            u = v = pick(shared[s], p, 2)
        elif mode == "reference":
            u = v = ref
        else:
            u = pick(rows[a], p, 1)
            v = pick(rows[b], q, 1)
            if mode == "ties":
                aa = rows[a] + (p[:, None] != np.arange(4))
                bb = rows[b] + (q[:, None] != np.arange(4))
                common = (aa == aa.min(axis=1, keepdims=True)) & (
                    bb == bb.min(axis=1, keepdims=True)
                )
                yes = common.any(axis=1)
                chosen = np.where(common[col, p], p, common.argmax(axis=1))
                u, v = np.where(yes, chosen, u), np.where(yes, chosen, v)
        states[0][a] = u.tolist()
        states[1][b] = v.tolist()
        for k, r, t in zip(s, a, b, strict=True):
            visit(k, r, t, u, v)

    visit(scheme, *trees, ref, ref)
    return trees, states, free, joint


def run_case(job):
    row, root, check = job
    start = process_time_ns()
    case = row["case"]
    src = Path(row["snapshot"]) / "source.pb"
    _, basis, price = snapshot(src)
    x = ft.data(f"literal-{SEED}/{case}")
    graph = Landscape(x)
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Frontier(x, h)
    template = scaffold(x, graph)
    stars = [ft.tree(x, 0, i) for i in range(256)]
    costs = [graph.score(layout(template, star)) for star in stars]
    best = sorted(range(256), key=lambda j: (costs[j], j))[:2]
    choices = []
    for rule in RULES:
        tick = process_time_ns()
        folder = root / case / rule
        if not check:
            folder.mkdir(parents=True, exist_ok=True)
        ids = best if rule == "oracle" else [0, 255]
        trees, states, free, joint = pair_assignment(
            x, template, [stars[i] for i in ids], rule
        )
        require(free == [costs[j] for j in ids], "complement pricing")
        chart = first
        data = {
            "case": case,
            "rule": rule,
            "source": str(src),
            "initial": price,
            "id1": ids[0],
            "id2": ids[1],
            "oracle": costs[best[0]],
            "top_count": sum(c == min(costs) for c in costs),
        }
        assigned = []
        for i, (t, state) in enumerate(zip(trees, states, strict=True), start=1):
            path = folder / f"{i}.pb"
            if not check:
                encode_source(path, x["reference"].encode(), [(t, state)])
            shape, obs, score = snapshot(path)
            require(
                obs == basis and shape == rooted(t) and score >= free[i - 1],
                "donor changed",
            )
            assigned.append(score)
            chart = Chart(h, rights(native(path), h.tips), chart)
            response = scorer.evaluate(chart)
            data.update(
                {
                    f"sha{i}": digest(path),
                    f"plain{i}": free[i - 1],
                    f"assigned{i}": score,
                    f"best{i}": response["best"],
                    f"count{i}": chart.derivations,
                    f"nodes{i}": len(chart.slots),
                    f"edges{i}": len(chart.edges),
                }
            )
        if rule in ("natural", "ties", "oracle"):
            require(assigned == free, "nonoptimal donor")
        if rule == "shared":
            require(sum(assigned) == joint, "unattained label optimum")
        if rule in ("shared", "reference"):
            require(
                chart.derivations == 257 and response["best"] == min(price, min(costs)),
                "incomplete support",
            )
        data.update(
            {
                "debt": sum(assigned) - sum(free),
                "minimum_debt": joint - sum(free),
                "recombined": min(*free, price) - response["best"],
                "tied": response["whole_ties"],
                "conditional": ",".join(
                    map(str, response["block"] + response["deficit"])
                ),
            }
        )
        choices.append((data, process_time_ns() - tick))
    print(
        case,
        [(r["rule"], r["debt"], r["count2"], r["best2"]) for r, _ in choices],
        flush=True,
    )
    return [r for r, _ in choices], {
        "case": case,
        "total_ns": process_time_ns() - start,
        **{r["rule"]: ns for r, ns in choices},
    }


def main(archive, pilot, check):
    root = archive / "policy/common"
    base = archive / "panel/roster.tsv"
    rows = read_rows(base)
    if pilot:
        rows = rows[:1]
    bank = root / ("pilot" if pilot else "files")
    with ProcessPoolExecutor(2) as pool:
        results = list(pool.map(run_case, [(r, bank, check) for r in rows]))
    if pilot:
        return
    flat = [q for record, _ in results for q in record]
    table(root / "menu.tsv", flat, check=check or (root / "menu.tsv").exists())
    if not check and not (root / "cost.tsv").exists():
        table(root / "cost.tsv", [c for _, c in results])
    files = [
        root / "plan.json",
        base,
        Path(__file__).resolve(),
        Path(__file__).with_name("foundry_policy.py").resolve(),
        root / "menu.tsv",
        root / "cost.tsv",
        *sorted(bank.glob("*/*/*.pb")),
    ]
    raw = (
        json.dumps({str(p): digest(p) for p in files}, sort_keys=True, indent=2) + "\n"
    )
    f = root / "lock.json"
    if not check and not f.exists():
        f.write_text(raw)
    require(f.read_text() == raw, "lock drift")
    print(digest(f), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--pilot", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.pilot, args.check)
