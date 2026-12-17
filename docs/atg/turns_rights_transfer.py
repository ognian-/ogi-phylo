"""Audit incremental witness beams against exact small languages after freezing donors."""

import argparse
from pathlib import Path

from bundles_probe import compressed
from cursors_rights_physical import OLD_SEED, SEED, Panel, ft
from cursors_rights_relax import relaxed
from turns_rights import digest, read_rows, require, seal, table, verify_pins
from turns_rights_screen import PRIMARY, SETUPS, WitnessChart


def audit(rows):
    cache = {}
    seen = {}
    for r in rows:
        key = r["group"], r["case"]
        if key not in cache:
            panel = Panel(*key)
            seed = SEED if key[0] == "fresh" else OLD_SEED
            _, msg, weights = compressed(ft.data(f"literal-{seed}/{key[1]}"))
            cache[key] = (panel, msg, weights)
        panel, msg, weights = cache[key]
        path = Path(r["checkpoint"])
        require(digest(path / "COMMIT.txt") == r["pin"], "commit")
        edges = panel.structural(path / "source.pb")
        if not int(r["jobs"]):
            charts = {k: WitnessChart(msg, weights, *k) for k in SETUPS}
            previous = set()
        require(previous <= edges, "retraction")
        prices = {}
        for k, chart in charts.items():
            shape, entry = chart.advance(edges - previous)
            if k == PRIMARY:
                require(
                    all(int(r[f]) == v for f, v in entry.items() if f != "cpu_ns"),
                    "changed beam",
                )
            prices[k] = (shape, entry)
        previous = edges
        # The next call is the independent grader, outside the forecast path.
        if (key, edges) not in seen:
            seen[key, edges] = relaxed(panel, edges)
        labels = seen[key, edges]
        baseline = int(r["baseline"])
        exact = baseline - labels["room"]
        require(labels["baseline"] == baseline, "incumbent")
        for shape, points in prices.values():
            price = points["price"]
            require(
                points["sitewise"] <= exact <= price == panel.price(shape), "unattained"
            )
            yield {
                **{f: r[f] for f in ("group", "case", "method", "jobs")},
                **labels,
                "gain": max(0, baseline - price),
                **{f: v for f, v in points.items() if f != "cpu_ns"},
            }


def run(archive, check):
    root = archive / "rights"
    files = [root / d for d in ("bridge/menu.json", "dynamic/screen.json")]
    for lock in files:
        verify_pins(lock)
    out = root / "dynamic/exact.tsv"
    table(
        out,
        list(audit(read_rows(root / "dynamic/screen.tsv"))),
        check=check or out.exists(),
    )
    seal(root / "dynamic/exact.json", [Path(__file__).resolve(), *files, out], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
