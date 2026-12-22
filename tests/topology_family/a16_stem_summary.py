"""Tabulate replayed retained stem probes.

python3 -B tests/topology_family/a16_stem_summary.py STEM_RESULTS OUTPUT_DIR
"""
import argparse
import json
from collections import Counter
from pathlib import Path

from a16_stems import BASE, digest
from campaign import table
from optimal import check
from projections import records


def collect(results, output):
    hashes = {k: v for v, k in (line.split() for line in BASE.read_text().splitlines())}
    summary = []
    per_box = []
    for mode in ("palette", "reroot"):
        out = results / mode
        report = json.loads((out / "regions.json").read_bytes())
        check(digest(out / "uppers.tsv") == hashes[f"replay/{mode}/uppers.tsv"],
              "unexpected count change")
        check(report["reroot"] == (mode == "reroot"), "wrong filter")
        runs = [json.loads((results / f"{mode}-{step}.json").read_bytes()) for step in ("produce", "verify")]
        check(all(r["complete"] for r in runs), "incomplete run")
        pairs = Counter()
        equal = Counter()
        squares = Counter()
        for row in records(out / "stem-moments.tsv"):
            box = int(row["box"])
            if int(row["retained"]):
                pairs[box] += 1
                equal[box] += int(row["equal"])
                squares[box] += row["square"] != "-"
        for probe in records(out / "stem-probes.tsv"):
            box = int(probe["box"])
            per_box.append((mode, box, probe["ids"], probe["functions"], pairs[box], equal[box], squares[box],
                            probe["support636"], probe["support166"], probe["minimum"],
                            probe["trials"], probe["rejected"], probe["prices"]))
        fields = ("boxes ids functions questions equal separated unresolved attempts illegal histograms joint "
                  "squares extra_pairs work").split()
        summary.append((mode, *(report["stem_" + field] for field in fields),
                        *(r[k] for r in runs for k in ("work", "peak_bytes")), report["upper"]))
    output.mkdir(exist_ok=True, parents=True)
    table(output / "d6-stems.tsv", "mode " + " ".join("stem_" + field for field in fields) +
          " produce_work produce_peak verify_work verify_peak upper", summary)
    table(output / "d6-stem-boxes.tsv",
          "mode box ids functions retained_pairs equal retained_squares support636 support166 minimum "
          "attempts rejected prices", per_box)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    collect(args.results, args.output)
