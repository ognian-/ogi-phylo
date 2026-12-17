"""Find a small relabeling of existing donors attaining a relaxed optimum.

An edge keeps the same ordered pair of clade partitions. Both new endpoint
labels come from existing physical vertices. We never submit the grafted tree.
"""

import argparse
from collections import defaultdict
from functools import cache
from pathlib import Path
from time import process_time_ns

from alternatives_rights import digest, ft, ordered
from alternatives_rights_pay import ledger
from cursors_rights import SEED, read_rows, require, seal, table
from cursors_rights_physical import OLD_SEED, Panel
from cursors_rights_plan import owner
from cursors_rights_relax import collapse
from foundry_policy import encode_source
from phase_tie_repair import snapshot


def part(node):
    return node[1] if isinstance(node, tuple) else node


def arc(e):
    u, k, v = e
    return part(u), k, part(v)


def key(t):
    return t if isinstance(t, int) else sum(map(key, t))


def target_edges(existing, target):
    """Minimize absent physical edges on one fixed rooted named topology."""
    options = defaultdict(set)
    for _, _, u in existing:
        options[part(u)].add(u)

    @cache
    def visit(t):
        if isinstance(t, int):
            return [(t, frozenset())]
        nodes = sorted(options[tuple(map(key, t))])
        require(nodes, "partition absent")
        result = []
        for u in nodes:
            edges = set()
            for child in t:
                choices = [sub | {(u, key(child), v)} for v, sub in visit(child)]
                edges.update(min(choices, key=lambda s: len(s - existing)))
            result.append((u, frozenset(edges)))
        return result

    return min(
        (edges | {(None, key(target), root)} for root, edges in visit(target)),
        key=lambda s: len(s - existing),
    )


def replacements(source, want, existing):
    """Enumerate compatible changes at endpoints of desired arcs in this donor."""
    index = {arc(e): e for e in source}
    compatible = [target for target in want if arc(target) in index]
    for mask in range(1, 1 << len(compatible)):
        remap = {}
        for i, (u, k, v) in enumerate(compatible):
            if mask >> i & 1:
                a, _, b = index[arc((u, k, v))]
                for prev, new in ((a, u), (b, v)):
                    require(remap.setdefault(prev, new) == new, "incoherent target")
        tree = frozenset((remap.get(u, u), k, remap.get(v, v)) for u, k, v in source)
        bits = sum(1 << j for j, e in enumerate(want) if e in tree)
        require(bits and collapse(source) == collapse(tree), "changed donor shape")
        yield bits, len(tree - existing), tree


def select(want, choices):
    """Minimum donor count for this target and library of substitutions."""
    reached = {0: ((0, 0, 0), ())}
    for i, (bits, arcs, debt, *_) in enumerate(choices):
        for before, (cost, indices) in tuple(reached.items()):
            after = before | bits
            if after == before:
                continue
            candidate = ((cost[0] + 1, cost[1] + arcs, cost[2] + debt), (*indices, i))
            if after not in reached or candidate < reached[after]:
                reached[after] = candidate
    require((1 << len(want)) - 1 in reached, "provenance gap")
    return reached[(1 << len(want)) - 1]


def materialize(x, path, tree):
    """Preserve child order, named leaves and observations in a donor."""
    shape, literal = ordered(path)
    tips = {v: 1 << i for i, v in enumerate(sorted(x["leaves"]))}
    node = {k: v for _, k, v in tree}
    states = {}

    def visit(t):
        if isinstance(t, str):
            genome = x["leaves"][t].encode()
            bits = tips[t]
        else:
            bits = sum(visit(c) for c in t)
            genome = node[bits][0]
        states[t] = [b"ACGT".index(n) for n in genome]
        return bits

    visit(shape)

    def row(u):
        if u is None:
            return x["reference"].encode()
        return (
            x["leaves"][sorted(tips)[u.bit_length() - 1]].encode()
            if isinstance(u, int)
            else u[0]
        )

    cost = sum(a != b for u, _, v in tree for a, b in zip(row(u), row(v), strict=True))
    return shape, states, cost, cost - literal


def history(archive, row):
    group, c = row["group"], row["case"]
    opening = owner(archive, group) / "rights/open" / c / "broad/run"
    run = archive / "rights/runs" / group / c / row["method"] / "run"
    yield opening / "source.pb"
    for folder in (opening, run):
        for i in [0, 1]:
            yield folder / f"donor-{i:06d}.pb"
    for i in range(int(row["jobs"]) // 2):
        for e in ledger(run / f"search-{i:06d}"):
            if e["event"] == "enrichment-offer" and (e["admitted"] or e["unchanged"]):
                yield Path(e["path"])


def prepare(archive, row, check):
    group, c, m, n = (row[k] for k in ("group", "case", "method", "jobs"))
    start = process_time_ns()
    panel = Panel(group, c)
    x = ft.data(f"literal-{SEED if group == 'fresh' else OLD_SEED}/{c}")
    root = archive / "rights"
    source = (
        root
        / "runs"
        / group
        / c
        / m
        / "run"
        / (f"search-{int(n) // 2 - 1:06d}" if int(n) else "grammar-000002")
    )
    current = panel.structural(source / "source.pb")
    existing = panel.names(current)
    relaxed = panel.names(collapse(current))
    price = min(map(panel.price, relaxed))
    goals = sorted((t for t in relaxed if panel.price(t) == price), key=repr)
    require(
        not existing.intersection(goals)
        and int(row["baseline"]) - price == int(row["room"]),
        "relaxation drift",
    )
    pool = [(path, panel.structural(path)) for path in history(archive, row)]
    require(
        frozenset.union(*(edges for _, edges in pool)) == current, "offer provenance"
    )
    alternatives = []
    count = 0
    for target in goals:
        required = sorted(target_edges(current, target) - current, key=repr)
        require(0 < len(required) <= 12, "target size")
        library = []
        for path, edges in pool:
            for bits, arcs, trial in replacements(edges, required, current):
                shape, states, cost, delta = materialize(x, path, trial)
                library.append((bits, arcs, delta, path, shape, states, cost, trial))
        score, which = select(required, library)
        alternatives.append(((len(required), *score), [library[j] for j in which]))
        count += len(library)
    score, chosen = min(alternatives, key=lambda a: a[0])
    directory = root / "bridge/files" / group / c / m / n
    if not check:
        directory.mkdir(parents=True, exist_ok=True)
    physical = current
    rows = []
    for i, (_, _, delta, path, shape, states, cost, trial) in enumerate(chosen):
        donor = directory / f"{i}.pb"
        if not check and not donor.exists():
            encode_source(donor, x["reference"].encode(), [(shape, states)])
        wire, values, actual = snapshot(donor)
        before, obs, _ = snapshot(path)
        require(
            wire == before
            and values == obs
            and cost == actual
            and ordered(donor)[0] == shape,
            "order or score",
        )
        require(panel.structural(donor) == trial, "wire mismatch")
        physical = physical | trial
        rows.append(
            {
                "group": group,
                "case": c,
                "method": m,
                "jobs": n,
                "i": i,
                "checkpoint": str(source),
                "before": row["baseline"],
                "goal": price,
                "arcs": score[0],
                "trials": count,
                "source": str(path),
                "donor": str(donor),
                "literal": cost,
                "cost_delta": delta,
                "pool_price": panel.minimum(physical),
            }
        )
    require(
        panel.minimum(physical) == price and panel.names(physical) <= relaxed,
        "target failure",
    )
    return rows, {
        "group": group,
        "case": c,
        "method": m,
        "jobs": n,
        "elapsed_cpu_ns": process_time_ns() - start,
    }


def run(archive, check):
    root = archive / "rights"
    folder = root / "bridge"
    folder.mkdir(exist_ok=True)
    records = []
    times = []
    for row in read_rows(root / "relax.tsv"):
        if int(row["room"]):
            sub, timing = prepare(archive, row, check)
            records.extend(sub)
            times.append(timing)
    menu = folder / "offers.tsv"
    table(menu, records, check=check or menu.exists())
    fp = folder / "cost.tsv"
    if not check and not fp.exists():
        table(fp, times)
    script = Path(__file__).resolve()
    pins = [
        root / "relax.tsv",
        script,
        script.with_name("cursors_rights_relax.py"),
        root / "finished.json",
        menu,
        fp,
    ]
    for r in records:
        pins.extend(
            [Path(r["donor"]), Path(r["source"]), Path(r["checkpoint"]) / "COMMIT.txt"]
        )
    seal(folder / "menu.json", pins, check)
    print("bridge", len(records), len(times), digest(menu))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
