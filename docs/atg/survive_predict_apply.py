"""Apply the survival forecast to a new TSV menu. Standard library only.

Run with COEFFICIENTS.json PREFIX.tsv. Write one action per case to stdout.
Add --scores to print all scored offers instead. See survive_predict.md.
"""

import argparse
import csv
import json
import math
import sys
from pathlib import Path


def require(condition, label):
    if not condition:
        raise ValueError(label)


def dot(a, b):
    v = math.fsum(x * y for x, y in zip(a, b, strict=True))
    require(math.isfinite(v), "nonfinite dot product")
    return v


def score(model, row):
    values = [float(row[k]) for k in model["columns"]]
    require(all(math.isfinite(v) for v in values), "nonfinite feature")
    early, flat = values[:2]
    require(early >= 0 and flat == int(early == 0), "inconsistent immediate gain")
    m = model["flat" if flat else "strict"]
    vector = [1]
    for v, mean, scale in zip(values, m["mean"], m["scale"], strict=True):
        require(scale > 0 and math.isfinite(scale) and math.isfinite(mean), "scaling")
        vector.append(min(4, max(-4, (v - mean) / scale)))
    a, b = zip(*m["logit_win_loss"], strict=True)
    logits = [dot(vector, a), dot(vector, b), 0]
    probs = [math.exp(v - max(logits)) for v in logits]
    win, loss, tie = [v / sum(probs) for v in probs]
    magnitudes = []
    for key in ("win", "loss"):
        top = m[key + "_max"]
        require(math.isfinite(top) and top >= 1, "magnitude cap")
        magnitudes.append(min(top, max(1, dot(vector, m[key]))))
    net = win * magnitudes[0] - loss * magnitudes[1]
    return {
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "win": win,
        "loss": loss,
        "tie": tie,
        "net": net,
    }


def apply(model, stream):
    """Treat the IDs as opaque and preserve order for exact ties."""
    reader = csv.DictReader(stream, delimiter="\t")
    columns = model["columns"]
    require(
        columns[:2] == ["early", "flat"] and len(columns) == len(set(columns)),
        "model columns",
    )
    expected = ["case", "candidate_id", *columns]
    require(
        reader.fieldnames and sorted(reader.fieldnames) == sorted(expected),
        "prefix header",
    )
    best = {}
    scores = []
    seen = set()
    for r in reader:
        key = r["case"], r["candidate_id"]
        require(None not in r and None not in r.values(), "ragged input")
        require(all(key) and key[1] != "hold" and key not in seen, "bad candidate key")
        seen.add(key)
        result = score(model, r)
        scores.append(result)
        if result["net"] > best.setdefault(key[0], ("hold", 0.5))[1]:
            best[key[0]] = key[1], result["net"]
    require(scores, "empty prefix")
    choices = [
        {"case": c, "model": "survive", "candidate_id": a} for c, (a, _) in best.items()
    ]
    return choices, scores


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("coefficients", type=Path)
    parser.add_argument("prefix", type=Path)
    parser.add_argument("--scores", action="store_true")
    args = parser.parse_args()
    with args.prefix.open(newline="") as stream:
        chosen, scores = apply(json.loads(args.coefficients.read_text()), stream)
    rows = scores if args.scores else chosen
    writer = csv.DictWriter(
        sys.stdout, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
    )
    writer.writeheader()
    writer.writerows(rows)


if __name__ == "__main__":
    main()
