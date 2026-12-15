"""E3 development coverage from prefixes only. No continuation rows."""

import argparse
import json
from pathlib import Path

import flow_transport as flow
import geo_panel as panel


def coverage(record):
    row, x, prefix, offers = panel.decode(record)
    data = flow.features(row, x, prefix, offers)
    items = {a["id"]: a for a in row["candidates"]}
    for basis in ("root", "physical"):

        def cols(block, field, basis=basis):
            return data[block][
                :,
                [
                    k.startswith(basis + "_") and k.endswith("_" + field)
                    for k in flow.NAMES[block]
                ],
            ]

        def changed(a, b, field):
            return (abs(cols(a, field) - cols(b, field)) > 1e-9).any(axis=1)

        def positive(block, field):
            return (cols(block, field) > 1e-9).any(axis=1)

        feature = {
            k: positive("raw", k)
            for k in ("births", "losses", "switch", "behind", "exposed", "hidden")
        }
        feature.update(
            {
                "invisible_gain": (cols("raw", "gain") > cols("raw", "visible")).any(1),
                "raw_square": positive("difference", "norm"),
                "filtered_square": positive("square", "norm"),
                "common_square": positive("common", "norm"),
                "square_extra": positive("square", "norm")
                & ~positive("difference", "norm"),
                "square_boundary": changed("square", "common", "norm"),
                "square_alignment": changed("square", "square_shuffle", "norm"),
                "causal_memory": changed("causal", "zero", "response"),
                "causal_alignment": changed("causal", "shuffle", "response"),
                "causal_filter": changed("causal", "ema", "response"),
                "incoming_differs": (
                    abs(
                        cols("causal", "response")[:, 0]
                        - cols("causal", "response")[:, 1]
                    )
                    > 1e-9
                ),
            }
        )
        for i, k in enumerate(flow.forecast.IDS):
            p = items[k]["physical"]
            yield {
                "uid": record["uid"],
                "candidate_id": k,
                "basis": basis,
                "gain": p["before"] - p["after"],
                **{n: int(f[i]) for n, f in feature.items()},
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    records = panel.panel(args.archive)
    rows = [row for r in records for row in coverage(r)]
    report = {}
    for basis in ("root", "physical"):
        for flat in (True, False):
            group = [
                r for r in rows if r["basis"] == basis and (r["gain"] == 0) == flat
            ]
            report[basis + ("_flat" if flat else "_gain")] = {
                "n": len(group),
                **{k: sum(r[k] for r in group) for k in list(group[0])[4:]},
            }
    report["operator_sha"] = panel.sha(Path(flow.__file__).read_bytes())
    report["panel_sha"] = panel.sha((args.archive / "panel/prefix.jsonl").read_bytes())
    panel.publish(
        args.out,
        {"coverage.tsv": panel.tsv(rows), "summary.json": panel.encode(report)},
        args.verify,
    )
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
