"""Fresh locked original and coordinated-label opening proposals."""

import argparse
import json
from itertools import combinations
from pathlib import Path
from time import process_time_ns

from foundry_policy import (
    Blocks,
    Chart,
    Supports,
    assign,
    digest,
    emit,
    encode_source,
    extras,
    ft,
    menu,
    native,
    read_rows,
    require,
    rights,
    rooted,
    snapshot,
    table,
)
from foundry_policy_common import pair_assignment
from foundry_policy_transfer import identify

SEED = 7719321
METHODS = ("greedy", "compensation", "natural", "shared")
TABLES = ("offers", "features", "stages", "candidates", "contexts", "labels", "cost")


def record(row, root, check):
    start = process_time_ns()
    case = row["case"]
    x = ft.data(f"literal-{SEED}/{case}")
    src = Path(row["snapshot"]) / "source.pb"
    original, basis, price = snapshot(src)
    require(
        price == int(row["admission"]) and original == rooted(ft.tree(x, 0, 0)),
        "different opening",
    )
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Supports(x, h)
    init, _ = scorer.priced(first)
    require(init["best"] == price and first.derivations == 1, "singleton")
    shapes = menu(x, price, case)
    folder = root / "files" / case
    literal = {}

    def write(i, tree, states, free, path):
        if not check:
            path.parent.mkdir(parents=True, exist_ok=True)
            encode_source(path, x["reference"].encode(), [(tree, states)])
        target, observed, cost = snapshot(path)
        require(
            target == rooted(tree) and observed == basis and cost >= free,
            "invalid assignment",
        )
        literal[i] = (free, rights(native(path), h.tips), path, digest(path), cost)
        return cost

    for i, tree in enumerate(shapes):
        states, cost = assign(x, tree)
        require(
            write(i, tree, states, cost, folder / f"{i}.pb") == cost <= price, "literal"
        )
    built = process_time_ns()
    ranked = sorted(literal, key=lambda i: (literal[i][0], i))
    greedy = tuple(sorted(ranked[:2]))
    require(literal[ranked[1]][0] < price, "missing strict")
    initial = {}
    data = {}

    def panel(i, j):
        if i not in initial:
            a = Chart(h, literal[i][1], first)
            initial[i] = (a, scorer.priced(a)[0])
        a, v = initial[i]
        end = Chart(h, literal[j][1], a)
        w, c = scorer.priced(end)
        data[i, j] = ((first, a, end), (init, v, w), c)
        require(w["best"] <= min(literal[i][0], literal[j][0]), "lost donor")
        return w["best"], end.derivations

    for i, j in combinations(range(len(shapes)), 2):
        panel(i, j)

    def compensation(pair):
        w = data[pair][1][-1]
        return int(w["best"] + (w["block"] + w["deficit"]).sum()), w["best"], pair

    chosen = {"greedy": greedy, "compensation": min(data, key=compensation)}
    extension = process_time_ns()
    index = next(i for i in ranked if len(shapes[i]) == 2)
    s, a, k = identify(x, shapes[index])
    stars = [ft.tree(x, a, j) for j in (k, k ^ 255)]
    labels = []
    for rule in ("natural", "shared"):
        tick = process_time_ns()
        trees, states, free, joint = pair_assignment(x, s, stars, rule)
        require(free[0] == literal[index][0], "binary roundtrip")
        ids = tuple(range(len(literal), len(literal) + 2))
        assigned = [
            write(i, t, state, price0, folder / rule / f"{n}.pb")
            for n, (i, t, state, price0) in enumerate(
                zip(ids, trees, states, free, strict=True), start=1
            )
        ]
        chosen[rule] = ids
        before_profile = process_time_ns()
        admission, npaths = panel(*ids)
        if rule == "natural":
            require(assigned == free, "independent labels")
            baseline = admission
        else:
            require(
                sum(assigned) == joint and npaths == 257 and admission <= baseline,
                "coordinated labels",
            )
        labels.append(
            {
                "case": case,
                "method": rule,
                "template": index,
                "orientation": k,
                "anchor": a,
                "scaffold": json.dumps(s, separators=(",", ":")),
                "first": free[0],
                "second": free[1],
                "assigned_first": assigned[0],
                "assigned_second": assigned[1],
                "debt": sum(assigned) - sum(free),
                "admission": admission,
                "paths": npaths,
            }
        )
        if rule == "natural":
            natural_ns = before_profile - tick
        else:
            shared_ns = before_profile - tick
    profiled = process_time_ns()
    keys = sorted(set().union(*(set(d[2]) for d in data.values())))
    target = [min(c.get(k, price + 1) for _, _, c in data.values()) for k in keys]
    candidates = []
    criteria = {}
    for pair, (chain, measures, c) in data.items():
        w = measures[-1]
        z = chain[-1]
        gap = [c.get(k, price + 1) - low for k, low in zip(keys, target, strict=True)]
        i, j = pair
        criteria[pair] = (max(gap), sum(gap))
        candidates.append(
            {
                "case": case,
                "i": i,
                "j": j,
                "first": literal[i][0],
                "second": literal[j][0],
                "best": w["best"],
                "cost": compensation(pair)[0],
                "worst": max(gap),
                "sum": sum(gap),
                "count": z.derivations,
                "edges": len(z.edges),
                "covered": len(c),
                "contexts": ",".join(str(c.get(v, "")) for v in keys),
            }
        )
    offers = []
    features = []
    stages = []
    for n, method in enumerate(METHODS):
        pair = chosen[method]
        i, j = pair
        parent = f"p{n:03d}"
        chain, measures, c = data[pair]
        row0 = {"case": case, "parent": parent}
        offers.append(
            {
                **row0,
                "method": method,
                "before": price,
                "price": min(literal[i][0], literal[j][0]),
                "i": i,
                "j": j,
                "admission": measures[2]["best"],
                "neutral": str(literal[i][2]),
                "child": str(literal[j][2]),
                "neutral_sha": literal[i][3],
                "child_sha": literal[j][3],
            }
        )
        features.append(
            {
                **row0,
                **extras(chain, measures),
                "first_literal": literal[i][0],
                "second_literal": literal[j][0],
                "worst": criteria[pair][0],
                "sum_regret": criteria[pair][1],
                "support": len(c),
            }
        )
        for stage, (z, m) in enumerate(zip(chain, measures, strict=True)):
            stages.append(emit(case, parent, z, stage, m))
    contexts = [
        {
            "case": case,
            "id": n,
            "slot": sum(k[1]),
            "partition": ",".join(map(str, k[1])),
            "genome": k[0].decode(),
            "floor": target[n],
        }
        for n, k in enumerate(keys)
    ]
    stats = {
        "case": case,
        "donors": len(literal),
        "pairs": len(data),
        "derivations": sum(z[-1].derivations for z, _, _ in data.values()),
        "messages": scorer.evals,
        "build_ns": built - start,
        "complementary_ns": profiled - extension,
        "natural_build_ns": natural_ns,
        "shared_build_ns": shared_ns,
        "process_ns": process_time_ns() - start,
    }
    print(
        case, *[r["admission"] for r in offers], stats["process_ns"] / 1e9, flush=True
    )
    return offers, features, stages, candidates, contexts, labels, [stats]


def run(archive, check):
    roster = archive / "panel/roster.tsv"
    root = archive / "paired"
    rows = read_rows(roster)
    require(len(rows) == 64 and all(r["seed"] == str(SEED) for r in rows), "cohort")
    results = [record(r, root, check) for r in rows]
    script = Path(__file__).resolve()
    files = [
        root / "plan.json",
        roster,
        script,
        *(
            script.with_name(n + ".py")
            for n in (
                "foundry_policy",
                "foundry_policy_common",
                "foundry_policy_transfer",
                "active_temporal_profiles",
                "memory_temporal_physical",
            )
        ),
    ]
    for idx, name in enumerate(TABLES):
        file = root / (name + ".tsv")
        flat = [item for record0 in results for item in record0[idx]]
        if name != "cost" or (not check and not file.exists()):
            table(file, flat, check=check or file.exists())
        files.append(file)
    files += sorted((root / "files").rglob("*.pb"))
    content = (
        json.dumps({str(p): digest(p) for p in files}, indent=2, sort_keys=True) + "\n"
    )
    lock = root / "lock.json"
    if not check and not lock.exists():
        temp = root / "lock.tmp"
        temp.write_text(content)
        temp.replace(lock)
    require(lock.read_text() == content, "lock drift")
    print("sealed", digest(lock), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
