"""Summarize common policies on matched founders across both producer regimes."""

import argparse
from pathlib import Path

import numpy as np

import adapt_spectrum as fit
import adapt_spectrum_grade as grade
import geo_panel as ep
import survive_predict as sp
from directed_geometry import check


def matched(q, verify):
    grade.alignment(q, True)
    n = fit.SCOPES["producer"]
    panels = {}
    files = ["spectrum/alignment.json"]
    for panel in fit.SCOPES:
        f = f"spectrum/{panel}/founders.tsv"
        files.append(f)
        rows = sp.read_rows(q / f)
        panels[panel] = {(r["case"], r["model"]): r for r in rows}
        check(
            len(rows)
            == len(panels[panel])
            == fit.SCOPES[panel] * len(fit.modes(panel)),
            "coverage",
        )
    summary = []
    for panel, data in panels.items():
        for model in fit.MODES:
            selected = [data[f"test-{c:03}", model] for c in range(n)]
            row = {"panel": panel, "model": model, "cases": n}
            for k in (
                "gain_mse",
                "brier",
                "pair_mse",
                "single_total",
                "pair_total",
                "single_regret",
                "pair_regret",
                "single_hits",
                "pair_hits",
                "pair_work",
            ):
                values = [s[k] for s in selected]
                row[k] = (
                    np.mean(list(map(float, values)))
                    if k in grade.MEANS
                    else sum(map(int, values))
                )
            summary.append(row)
            print(panel, model, *(round(float(v), 5) for v in list(row.values())[3:]))
    output = ep.tsv(summary)
    seal = ep.encode(
        {
            "inputs": ep.pins(q, files),
            "files": {"matched.tsv": ep.sha(output)},
            "source": ep.pins(ep.SOURCE, ["adapt_spectrum_match.py"]),
        }
    )
    ep.publish(q / "spectrum", {"matched.tsv": output, "matched.json": seal}, verify)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    matched(args.q.resolve(), args.verify)
