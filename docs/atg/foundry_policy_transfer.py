"""Exploratory application of label agreement on the actual greedy scaffolds."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

from construct_panel_donors import seal
from foundry_policy import menu
from foundry_policy_common import (
    SEED,
    Blocks,
    Chart,
    Frontier,
    Landscape,
    encode_source,
    ft,
    layout,
    native,
    pair_assignment,
    read_rows,
    require,
    rights,
    rooted,
    snapshot,
    table,
)


def identify(x, t):
    """Recover the terminal assignment and anchor pairing of a binary resolution."""
    sub = {}
    for a in range(2):
        for k in (0, 255):
            for i, chunk in enumerate(ft.tree(x, a, k)):
                sub[rooted(chunk)] = (i, a, int(k == 255))
    observed = {}

    def walk(v):
        if rooted(v) in sub:
            i, a, b = sub[rooted(v)]
            observed[i] = a if i >= 8 else b
            return i
        require(not isinstance(v, str) and len(v) == 2, "invalid scaffold")
        return tuple(walk(c) for c in v)

    s = walk(t)
    require(len(observed) == 10 and observed[8] == observed[9], "assignment")
    code = sum(observed[i] << i for i in range(8))
    anchor = observed[8]
    require(
        rooted(layout(s, ft.tree(x, anchor, code))) == rooted(t), "scaffold roundtrip"
    )
    return s, anchor, code


def worker(args):
    archive, r, greedy, minimum, check = args
    start = process_time_ns()
    case = r["case"]
    x = ft.data(f"literal-{SEED}/{case}")
    src = Path(r["snapshot"]) / "source.pb"
    _, basis, price = snapshot(src)
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Frontier(x, h)
    graph = Landscape(x)
    donors = menu(x, price, case)
    templates = []
    for i, t in enumerate(donors):
        if len(t) != 2:
            continue
        s, a, k = identify(x, t)
        costs = [graph.score(layout(s, ft.tree(x, a, j))) for j in range(256)]
        require(
            costs[k] == snapshot(archive / f"policy/files/{case}/{i}.pb")[2],
            "literal changed",
        )
        templates.append((costs[k], min(costs), i, s, a, k))
    cheapest = min(templates, key=lambda item: (item[0], item[2]))
    strongest = min(templates, key=lambda item: (item[1], item[0], item[2]))
    require(cheapest[0] == int(greedy["price"]), "nonbinary greedy")
    rows = []
    for mode, template in [("greedy", cheapest), ("scan", strongest)]:
        literal, lower, i, s, a, k = template
        stars = [ft.tree(x, a, j) for j in (k, k ^ 255)]
        for rule in ("natural", "ties", "shared"):
            tree, states, free, joint = pair_assignment(x, s, stars, rule)
            require(free[0] == literal, "wrong control")
            z = first
            debt = -sum(free)
            folder = archive / "policy/transfer" / case / mode / rule
            if not check:
                folder.mkdir(parents=True, exist_ok=True)
            for n, (shape, label) in enumerate(zip(tree, states, strict=True), start=1):
                file = folder / f"{n}.pb"
                if not check:
                    encode_source(file, x["reference"].encode(), [(shape, label)])
                actual, obs, cost = snapshot(file)
                require(obs == basis and actual == rooted(shape), "changed input")
                debt += cost
                z = Chart(h, rights(native(file), h.tips), z)
            score = scorer.evaluate(z)["best"]
            require(lower <= score <= min(free), "admission")
            if rule == "shared":
                require(
                    z.derivations == 257
                    and score == lower
                    and debt == joint - sum(free),
                    "missing combinations",
                )
            else:
                require(debt == 0, "lossy control")
            rows.append(
                {
                    "case": case,
                    "mode": mode,
                    "rule": rule,
                    "template": i,
                    "orientation": k,
                    "anchor": a,
                    "literal": literal,
                    "other": free[1],
                    "greedy": greedy["admission"],
                    "best_original": minimum,
                    "debt": debt,
                    "paths": z.derivations,
                    "admission": score,
                    "oracle": lower,
                }
            )
    print(
        case,
        greedy["admission"],
        minimum,
        rows[2]["admission"],
        rows[5]["admission"],
        flush=True,
    )
    return rows, {"case": case, "process_ns": process_time_ns() - start}


def run(archive, check):
    root = archive / "policy/transfer"
    parent = root.parent
    greedy = {
        r["case"]: r
        for r in read_rows(parent / "offers.tsv")
        if r["method"] == "greedy"
    }
    c = read_rows(parent / "candidates.tsv")
    roster = read_rows(archive / "panel/roster.tsv")
    tasks = [
        (
            archive,
            r,
            greedy[r["case"]],
            min(int(v["best"]) for v in c if v["case"] == r["case"]),
            check,
        )
        for r in roster
    ]
    with ProcessPoolExecutor(2) as pool:
        results = list(pool.map(worker, tasks))
    file = root / "menu.tsv"
    table(file, [r for rows, _ in results for r in rows], check=check or file.exists())
    if not check and not (root / "cost.tsv").exists():
        table(root / "cost.tsv", [r for _, r in results])
    seal(
        root / "lock.json",
        [
            Path(__file__).resolve(),
            parent / "lock.json",
            parent / "common/lock.json",
            file,
            root / "cost.tsv",
            *sorted(root.glob("test-*/*/*/*.pb")),
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
