"""Exploratory counts of coherent histories reachable before and after the wide donor."""

import argparse
import contextlib
import io
from math import prod
from pathlib import Path

from construct_panel_donors import seal
from directed_oracle import menu_for
from frontier_actions import digest, require, table
from shift_panel_fresh import SEED
from survive_predict import read_rows


def rights(menu):
    """Constant and linear coefficients by number of uninstalled named arcs."""
    counts = {}
    edges = set()
    missing = set()
    u = menu.u
    for v in menu.order:
        a, b = 1, 0
        for pool in menu.slots.get(v, ()):
            x = y = 0
            for child, mark in pool:
                c, d = counts[child]
                edge = (u.partitions[v], u.cover[child], u.partitions[child])
                if mark is None:
                    edges.add(edge)
                    x += c
                    y += d
                else:
                    missing.add(edge)
                    y += c
            a, b = a * x, a * y + b * x
        counts[v] = a, b
    constant = sum(counts[top][0] for top in menu.tops)
    linear = sum(counts[top][1] for top in menu.tops)
    require(constant > 0 and len(missing) == len(menu.contact), "ambiguous contacts")
    # Keep physical candidate identities separate. Distinct state assignments
    # or paths in the source can induce the same named topology.
    paths = {v: 1 for v in u.leaves}
    for v in sorted(u.groups, key=lambda x: len(u.cover[x])):
        paths[v] = prod(sum(paths[child] for child in family) for family in u.groups[v])
    return (
        {"D": constant, "E": linear, "P": sum(paths[top] for top in u.roots)},
        edges,
        missing,
    )


def compare(first, second):
    require(first.u.identity == second.u.identity, "changed alignment")
    a, before, old = rights(first)
    b, after, new = rights(second)
    require(before <= after and b["D"] >= a["D"], "lost support")
    parts = lambda m: {m.u.partitions[v] for v in m.slots}
    covers = lambda m: {m.u.cover[v] for v in m.slots}
    return {
        "installed": len(after),
        "before": len(before),
        "extra": b["D"] - a["D"],
        "optional": len(new),
        "unblocked": len(old & after),
        "new_partitions": len(parts(second) - parts(first)),
        "new_edges": len(after - before),
        "new_marks": len(new - old),
        "new_aliases": len(second.u.groups) - len(first.u.groups),
        **{
            f"{stage}_{key}": data[key]
            for key in a
            for stage, data in (("pre", a), ("post", b))
        },
        "max_cover": max(map(len, covers(second) - covers(first)), default=0),
    }


def pairs(q, files):
    for seed in range(SEED - 4, SEED + 1):
        fresh = seed == SEED
        root = q if fresh else q.parent / "atg-construct.Ds7nvgQZ"
        folder = root / "policy" / str(seed)
        path = q / "policy/roster.tsv" if fresh else folder / "history.tsv"
        files.append(path)
        owners = set()
        for row in read_rows(path):
            if not fresh and row["method"] != "wide":
                continue
            case = row["case"]
            require(case not in owners, "repeated case")
            owners.add(case)
            run = folder / case / "wide/run"
            checkpoint = Path(row["snapshot"]) if fresh else run / row["admission"]
            before = run / "import/source.pb"
            after = checkpoint / "source.pb"
            if fresh:
                commit = checkpoint / "COMMIT.txt"
                files.append(commit)
                require(
                    digest(commit) == row["commit"]
                    and digest(after) == commit.read_text().splitlines()[1],
                    "held grammar",
                )
            else:
                require(digest(after) == row["source_sha"], "changed admitted grammar")
            files.extend([before, after])
            with contextlib.redirect_stdout(io.StringIO()):
                first = menu_for([before])
                second = menu_for([after])
            yield {"seed": seed, "case": case, **compare(first, second)}
        require(len(owners) == 64, "missing panel")


def main(q, check):
    root = q / "panel"
    files = [Path(__file__)]
    rows = list(pairs(q, files))
    path = root / "access.tsv"
    table(path, rows, check=check or path.exists())
    seal(root / "access.json", [*files, path], check)
    print(path, len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
