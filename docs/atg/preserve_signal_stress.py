"""Controlled stress test on new strict NNI donors, held out from the input probes."""

import argparse
import time
from pathlib import Path

import numpy as np
from bundles_probe import compressed
from preserve_signal import (
    MODELS,
    TEST,
    TRAIN,
    Landscape,
    contrast,
    design,
    digest,
    ft,
    materialize,
    native,
    prior,
    read_rows,
    require,
    rights,
    scores,
    seal,
    snapshot,
    table,
)
from preserve_signal_delta import Delta

CHALLENGE = ("extra", "surplus", "saving", "ties")


def alternatives(g, w):
    ranked = sorted(g.moves(w).items(), key=lambda z: (-z[1][0], z[0]))
    return [(i + 5, *r) for i, r in enumerate(ranked[4:8])]


def batch(root, training):
    seed = TRAIN if training else TEST
    rows = prior(root) if training else read_rows(root / "rights/roster.tsv")
    raw = []
    labels = []
    for c in sorted({r["case"] for r in rows}):
        x = ft.data(f"literal-{seed}/{c}")
        g = Landscape(x)
        tips, tip, weights = compressed(x)
        cases = sorted(
            (r for r in rows if r["case"] == c), key=lambda r: r["arm"], reverse=True
        )
        for r in cases:
            path = Path(r["snapshot"])
            opening = rights(native(path / "source.pb"), tips)
            w, _, value = snapshot(Path(r["witness"]))
            offers = []
            for rank, split, (gain, tree) in alternatives(g, w):
                candidate = materialize(x, g, tree)
                delta = Delta(opening, candidate)
                costs = delta.prices(tip, weights)
                literal = value - gain
                score = int(costs.min(initial=literal))
                require(
                    delta.count[None].get(1, 0) == 1, "novel incoming path expected"
                )
                offers.append(
                    {
                        "case": c,
                        "arm": r["arm"],
                        "rank": rank,
                        "split": split,
                        "input": value,
                        "literal": literal,
                        "mixed": delta.mixed,
                        "total": delta.total,
                        "ties": int((costs == literal).sum()),
                        "better": int((costs < literal).sum()),
                        "score": score,
                        "surplus": literal - score,
                    }
                )
            raw.extend(offers)
            labels.append(
                {
                    "case": c,
                    "arm": r["arm"],
                    "offers": len(offers),
                    "extra": round(
                        float(np.log1p(sum(o["mixed"] for o in offers))), 10
                    ),
                    "surplus": max((o["surplus"] for o in offers), default=0),
                    "saving": max((value - o["score"] for o in offers), default=0),
                    "ties": sum(o["ties"] for o in offers),
                }
            )
    return raw, labels


def select(raw):
    by = {(r["case"], r["arm"], r["rank"]): r for r in raw}
    keys = []
    for (case, arm, rank), a in by.items():
        if arm != "thin":
            continue
        b = by[case, "broad", rank]
        require(
            a["split"] == b["split"] and a["literal"] == b["literal"],
            "different challenge",
        )
        keys.append(
            (
                -abs(a["surplus"] - b["surplus"]),
                -abs(a["mixed"] - b["mixed"]),
                case,
                rank,
            )
        )
    seen = set()
    out = []
    for _, _, c, rank in sorted(keys):
        if c in seen:
            continue
        seen.add(c)
        out.extend(by[c, k, rank] for k in ("thin", "broad"))
        if len(seen) == 8:
            break
    return out


def run(root, check=False):
    started = time.process_time()
    out = root / "signal"
    old = read_rows(out / "train.tsv")
    new = read_rows(out / "predictions.tsv")
    raw, labels = batch(root, True)
    require(
        [(r["case"], r["arm"]) for r in labels] == [(r["case"], r["arm"]) for r in old],
        "training order",
    )

    def write(name, data):
        path = out / (name + ".tsv")
        table(path, data, check=check or path.exists())
        return path

    a = write("stress-train", raw)
    b = write("stress-old", labels)
    prior_idx = [i for i, x in enumerate(labels) if x["offers"]]
    subset = [old[i] for i in prior_idx]
    y = contrast(np.array([[labels[i][key] for key in CHALLENGE] for i in prior_idx]))
    predictions = [{"case": r["case"], "arm": r["arm"]} for r in new]
    for mode in MODELS:
        vals = contrast(
            scores(
                design(subset),
                y,
                design(new),
                mode=mode,
                groups=[r["case"] for r in subset],
            )
        )
        for row, v in zip(predictions, vals, strict=True):
            for key, number in zip(CHALLENGE, v, strict=True):
                row[mode + "_" + key] = round(float(number), 10)
    p = write("stress-predictions", predictions)
    files = [
        out / "stress-plan.json",
        out / "lock.json",
        Path(__file__),
        Path(__file__).with_name("preserve_signal_delta.py"),
        a,
        b,
        p,
    ]
    seal(out / "stress-lock.json", files, check)
    print(
        "locked",
        digest(out / "stress-lock.json"),
        len(raw),
        time.process_time() - started,
        flush=True,
    )
    raw, labels = batch(root, False)
    require(
        [(r["case"], r["arm"]) for r in labels] == [(r["case"], r["arm"]) for r in new],
        "held order",
    )
    files = [
        out / "stress-lock.json",
        write("stress-test", raw),
        write("stress-labels", labels),
        write("stress-selected", select(raw)),
    ]
    seal(out / "stress-grade.json", files, check)
    print("graded", len(raw), time.process_time() - started, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.check)
