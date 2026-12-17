"""Combine complete and intermediate native witnesses by named clade."""

import json
from argparse import ArgumentParser
from pathlib import Path

from cursors_signal import Forest
from repairs_signal import forest, require
from stitches_signal import PREVIOUS
from stitches_signal_chart import Chart


def run(root, check=False):
    d = root / "signal"
    g = forest(root.parent / PREVIOUS, "d10", True)
    h = Chart(g)
    results = []
    for path in sorted((d / "refined").glob("*/paid.json")):
        for record in json.loads(path.read_text()):
            q = path.parent / f"{record['step']:02}"
            t = Forest(q)
            require(
                t.obs == g.obs and t.names == g.names and t.reference == g.reference,
                "observations",
            )
            h.labels.append(str(q))
            for n in t.nodes(t.witness):
                if n >= t.n:
                    a, b = t.children[n]
                    h.note(t.tax[a], t.tax[b], len(h.labels) - 1)
    results.append(h.solve("native", d / "native.pb", check))
    h.close()
    results.append(h.solve("closed", d / "closed.pb", check))
    # Insert unions and differences of close crossing clades, when they have
    # a direct decomposition into existing clades. No guessed leaves.
    old = set(h.edges) | set(h.tips)
    for x in sorted(old):
        for y in sorted(old):
            if y >= x:
                break
            shared = x & y
            if shared and shared not in (x, y) and shared in old:
                if x ^ shared in old:
                    h.note(y, x ^ shared, -2)
                if y ^ shared in old:
                    h.note(x, y ^ shared, -2)
    h.close()
    results.append(h.solve("cross", d / "cross.pb", check))
    (d / "chart.json").write_text(json.dumps(results))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.root, a.check)
