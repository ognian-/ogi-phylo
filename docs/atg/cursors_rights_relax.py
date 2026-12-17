"""Price the complete same-partition relabeling envelope of a physical grammar."""

import argparse
from pathlib import Path

from cursors_rights import read_rows, require, table
from cursors_rights_physical import Panel


def collapse(edges):
    def identify(u):
        return (b"", u[1]) if isinstance(u, tuple) else u

    return frozenset((identify(u), k, identify(v)) for u, k, v in edges)


def relaxed(panel, edges):
    names = panel.names(edges)
    broader = panel.names(collapse(edges))
    require(names <= broader, "missing existing topology")
    best = panel.minimum(edges)
    new = broader - names
    return {
        "baseline": best,
        "actual": len(names),
        "unlocked": len(new),
        "tied": sum(panel.price(t) == best for t in new),
        "strict": sum(panel.price(t) < best for t in new),
        "room": best - min(map(panel.price, broader)),
    }


def run(archive, check):
    root = archive / "rights"
    rows = []
    for row in read_rows(root / "active.tsv"):
        group, c = row["group"], row["case"]
        panel = Panel(group, c)
        for m in ("alternate", "merged", "reverse"):
            folder = root / "runs" / group / c / m / "run"
            for j in (0, 1, 2, 4):
                name = "grammar-000002" if not j else f"search-{j - 1:06d}"
                src = folder / name / "source.pb"
                edges = panel.structural(src)
                rows.append(
                    {
                        "group": group,
                        "case": c,
                        "method": m,
                        "jobs": 2 * j,
                        **relaxed(panel, edges),
                    }
                )
    path = root / "relax.tsv"
    table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
