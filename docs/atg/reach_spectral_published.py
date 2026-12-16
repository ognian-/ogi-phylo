"""Price two further strict steps on the literal selected by each neutral parent."""

import argparse
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from construct_spectral_graph import Landscape
from frontier_actions import digest, require
from phase_tie_repair import snapshot
from reach_spectral import SEED
from survive_predict import read_rows


def extension(g, child):
    first = g.moves(child)
    replies = [g.moves(x) for _, x in first.values()]
    gains = [v for v, _ in first.values()]
    second = [
        u + max((z[0] for z in m.values()), default=0)
        for u, m in zip(gains, replies, strict=True)
    ]
    return {
        "first": len(first),
        "second": sum(map(len, replies)),
        "splits": len(set().union(*replies)),
        "one": max(gains, default=0),
        "two": max(second, default=0),
    }


def main(q, check):
    root = q / "spectral"
    f = q / "temporal/fresh/parents.tsv"
    files = [
        f,
        root / "secondary.json",
        Path(__file__),
        Path(__file__).with_name("construct_spectral_graph.py"),
    ]
    inputs = {str(p): digest(p) for p in files}
    rows = []
    previous = None
    for offer in read_rows(f):
        case = offer["case"]
        if case != previous:
            previous = case
            g = Landscape(ft.data(f"literal-{SEED}/{case}"))
        child = Path(offer["child"])
        require(digest(child) == offer["child_sha"], "unmatched proposal")
        t, _, price = snapshot(child)
        require(g.score(t) == price == int(offer["price"]), "source")
        rows.append(
            {"case": case, "method": offer["parent"], "quote": price, **extension(g, t)}
        )
    data = ep.tsv(rows)
    out = {
        "published.tsv": data,
        "published.json": ep.encode({"inputs": inputs, "published": ep.sha(data)}),
    }
    ep.publish(root, out, check)
    print(ep.sha(out["published.json"]), len(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
