"""Write A14 block comparisons after a14_blocks.sh and a14_blocks.py."""
import argparse
from pathlib import Path
from shutil import copyfile

from campaign import table
from grammar import PUBLICATION
from joint import read
from optimal import check
from projections import records


def report(folder, out):
    out.mkdir(parents=True, exist_ok=True)
    control = list(records(PUBLICATION / "A13-B13/controls.tsv"))
    metrics, observed = [], []
    for case in ("d2", "d5", "d7", "d8"):
        report = read(folder / case / "blocks.json")
        generation, replay = (read(folder / f"{case}-{step}.json") for step in ("produce", "verify"))
        check(generation["complete"] and replay["complete"], "missing successful replay")
        metrics.append([case, report["boxes"], report["cuts"], report["charts"], report["joins"],
                        report["proofs"], generation["work"], generation["peak_bytes"],
                        replay["work"], replay["peak_bytes"]])
        if case == "d2":
            continue
        exact = read(folder / ("control-" + case) / "disjoint.json")
        baseline = [r for r in control if r["case"] == case]
        score, = {int(r["score"]) for r in baseline}
        count = sum(int(r["minimizers"]) for r in baseline)
        check(score == exact["score"] == report["ceiling"] and count == int(exact["trees"]),
              "exact control differs from A13")
        check(report["cuts"] == 0 and
              exact["residual"] == report["candidates"] == report["closure_upper"] and
              count <= int(report["closure_upper"]), "changed unfiltered control")
        observed.append([case, score, count, report["closure_upper"]])
    table(out / "d2-block-controls.tsv", "case optimum exact_count block_upper", observed)
    table(out / "d2-block-work.tsv",
          "case boxes cuts charts joins proofs produce_work produce_peak_bytes verify_work verify_peak_bytes",
          metrics)
    copyfile(folder / "d2/block-counterexamples.tsv", out / "d2-block-counterexamples.tsv")
    placement = [list(r.values()) for r in records(folder / "d2/block-placements.tsv")
                 if r["kind"] == "ban" or (int(r["first"]), int(r["second"])) in ((0, 1), (26, 64), (33, 39))]
    check(len(placement) == 23, "missing diagnostic panel")
    table(out / "d2-block-placements.tsv", "box cut kind first second row ban_hits score", placement)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    report(args.folder, args.out)
