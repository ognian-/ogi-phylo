"""Secondary provenance checks for producer publications at jobs three through eight."""

import argparse
import time
from pathlib import Path

from bundles_probe import compressed
from preserve_signal import TEST, digest, ft, read_rows, require, table
from preserve_signal_real import ledger_prices


def extend(root, horizon, check):
    started = time.process_time()
    src = root / "rights"
    rows = read_rows(src / ("four.tsv" if horizon == 4 else "eight.tsv"))
    prev = {
        (r["case"], r["arm"]): r
        for r in read_rows(src / ("native.tsv" if horizon == 4 else "four.tsv"))
    }
    offers = []
    results = []
    for r in rows:
        case, arm = r["case"], r["arm"]
        tips, tip, weights = compressed(ft.data(f"literal-{TEST}/{case}"))
        folder = Path(r["folder"]) / "run"
        snapshot = folder / "grammar-000000"
        require(
            digest(snapshot / "source.pb") == prev[case, arm]["pin"],
            "lost upstream rights",
        )
        for j in range(1 if horizon == 4 else 2):
            h = (4 if horizon == 4 else 6) + 2 * j
            z = {
                "case": case,
                "arm": arm,
                "snapshot": str(snapshot),
                "folder": str(folder),
                "admission": r[f"job{h - 2}"],
                "job2": r[f"job{h}"],
            }
            records = ledger_prices(z, tips, tip, weights, j)
            offers.extend([{"horizon": h, **p} for p in records])
            results.append(
                {
                    "case": case,
                    "arm": arm,
                    "horizon": h,
                    "offers": len(records),
                    "price": r[f"job{h}"],
                    **{
                        k: sum(p[k] for p in records)
                        for k in (
                            "mixed",
                            "ties",
                            "better",
                            "surplus",
                            "skipped",
                            "total",
                        )
                    },
                }
            )
            snapshot = folder / f"search-{j:06d}"
        require(digest(snapshot / "source.pb") == r["pin"], "wrong endpoint")
    for suffix, data in (("coverage", offers), ("actual", results)):
        dst = root / "signal" / f"follow{horizon}-{suffix}.tsv"
        table(dst, data, check=check or dst.exists())
    print(horizon, len(results), len(offers), time.process_time() - started, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--horizon", type=int, choices=(4, 8), required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    extend(args.root.resolve(), args.horizon, args.check)
