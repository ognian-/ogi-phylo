"""Independently price the joint grammar and measure exactly what was added."""
import argparse
import subprocess
from pathlib import Path

from a15_founder import check, table
from a15_temporal import rows


def audit(run, previous, mode):
    work = run/"pool"
    base = run/"acceptance"
    defs = {"K": ("panel-629", "repriced", 0), "L": ("panel-640", "repriced", 0),
            "M": ("panel-640", "closure", 1)}
    graphs = []
    for label, (folder, filename, i) in defs.items():
        dest = work/f"{label}.receipt"
        if mode == "begin" and label != "K":
            return
        if mode == "compare" or (mode == "finish" and label == "K"):
            continue
        receipt = rows(work/folder/"batches.tsv")[i]
        check(receipt["best"] == "629", "new score requires its own independent price")
        totals = subprocess.check_output([base/"audit", "build", base/"obs.txt",
            work/folder/f"{filename}.tsv", receipt["optimum"], work/label, "support"], text=True)
        dest.write_text(totals)
        print(label, *totals.strip().split("\t")[:4], flush=True)
    for label in defs:
        graphs.append([label, *(work/f"{label}.receipt").read_text().strip().split("\t")[:-2]])
    table(work/"graphs.tsv", "panel states rules spans splits named classes products signature_entries comparisons", graphs)
    counts = {r[0]: r[5] for r in graphs}
    counts["J"] = rows(previous/"acceptance/joint-result/batches.tsv")[-1]["optimum"]
    names = {label: work/f"{label}.q.tsv" for label in defs}
    names["J"] = base/"J-before.q.tsv"
    edges = []
    for x, y in (("J", "K"), ("K", "L"), ("L", "M")):
        result = subprocess.check_output([base/"audit", "compare", names[x], counts[x], names[y], counts[y]], text=True)
        values = list(map(int, result.strip().split("\t")[:-2]))
        overlap, dropped, added = values[15:18]
        check(overlap == int(counts[x]) and dropped == 0 and
              added == int(counts[y])-int(counts[x]), "missing old winners")
        edges.append([x, y, *values])
        print(x, y, dropped, added, flush=True)
    table(work/"transitions.tsv", "before after old_states new_states intersecting_pairs old_gone old_split spans_split "
          "max_images new_unseen new_merged spans_merged max_preimages equal_contexts gained_contexts lost_contexts "
          "crossed_contexts overlap dropped added dropped_local dropped_exterior added_local added_exterior "
          "novel_splits positive_alone best_alone add_zero add_one add_two add_three_plus", edges)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("previous", type=Path)
    cli.add_argument("--stage", choices=("begin", "finish", "compare", "all"), default="all")
    args = cli.parse_args()
    audit(args.run, args.previous, args.stage)
