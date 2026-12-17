"""Prior-only paired forecasts of production access at fixed incumbent."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
import numpy as np
from bundles_probe_gate import gate
from construct_panel_donors import seal
from construct_spectral_graph import Landscape
from foundry_policy import assign
from frontier_actions import digest, ledger, require, table
from memory_shared import scores
from memory_temporal_physical import native, rights
from phase_tie_repair import snapshot
from survive_predict import read_rows

OLD = "atg-bundles.I7Sm4FPE"
TRAIN, TEST = 7719321, 7719322
MODELS = ("direct", "normalized", "spectral", "residual", "shuffle")
TARGETS = ("extra", "surplus", "saving", "producer")


def materialize(x, g, tree):
    """Match physical partition labels using free Sankoff traceback."""
    states, score = assign(x, tree)
    require(score == g.score(tree), "literal mismatch")
    bases = np.frombuffer(b"ACGT", np.uint8)
    result = set()

    def visit(t):
        if isinstance(t, str):
            key = g.names[t]
            return key, key
        children = [visit(u) for u in t]
        bits = tuple(sorted(k for k, _ in children))
        key = bases[states[t]].tobytes(), bits
        for k, v in children:
            result.add((key, k, v))
        return sum(bits), key

    mask, top = visit(tree)
    result.add((None, mask, top))
    return result


def trials(x, g, w):
    moves = g.moves(w)
    probes = []
    for split, (gain, tree) in sorted(moves.items(), key=lambda z: (-z[1][0], z[0]))[
        :4
    ]:
        first = materialize(x, g, tree)
        replies = g.moves(tree)
        second = None
        if replies:
            key = min(replies, key=lambda z: (-replies[z][0], z))
            second = materialize(x, g, replies[key][1])
        probes.append((gain, first, second))
    return probes


def probe(archive, probes, winner):
    """Count complete paths absent from both earlier and incoming catalogs."""
    n = gate([archive])[0]
    arrivals = []
    for gain, first, second in probes:
        size, mix, _ = gate([archive, first])
        links = len(first & archive)
        after = archive | first
        more = gate([after, second])[1] if second else 0
        arrivals.append((gain, mix, more, links, size))
    a = np.zeros((4, 5))
    a[: len(arrivals)] = arrivals
    gain, mix, more, links, _ = a.T
    weights = np.where(gain > 0, gain, 0)
    weights /= max(1, weights.sum())
    counts = mix + more
    # A local transition kernel over a fixed set of alternative producer probes.
    matrix = np.column_stack([np.log1p(a[:, :4]), mix > 0, more > 0])
    gram = matrix @ matrix.T
    d = np.sqrt(np.maximum(1, gram.sum(axis=1)))
    normalized = gram / d[:, None] / d
    value = np.log1p(counts)
    propagated = np.linalg.solve(np.eye(4) - 0.5 * normalized, value)
    return {
        "paths": n,
        "edges": len(archive),
        "winner_overlap": len(archive & winner),
        "probes": len(arrivals),
        "gain": int(max(gain)),
        "first": int(mix.sum()),
        "next": int(more.sum()),
        "join": int(links.sum()),
        "joined": int(np.count_nonzero(counts)),
        "access": round(float(weights @ value), 10),
        "kernel": round(float(weights @ propagated), 10),
        "peak": int(max(counts)),
        **{f"n{i}": int(v) for i, v in enumerate(counts)},
    }


def outcomes(folder, oldpaths, admission, tips, score, producer):
    path = folder / "search-000000"
    visits = [
        r for r in ledger(path) if r["event"] == "enrichment-offer" and r.get("settled")
    ]
    surplus = sum(
        min(int(r["start_TOTAL"]), int(r["TOTAL"])) - int(r["settled_TOTAL"])
        for r in visits
    )
    require(surplus >= 0, "unexpected settlement")
    end = rights(native(path / "source.pb"), tips)
    newpaths = gate([end])[0]
    added = sum(int(r["admitted"] and not r["unchanged"]) for r in visits)
    residual = newpaths - oldpaths - added
    require(residual >= 0, "unexpected rights shrinkage")
    return {
        "extra": round(float(np.log1p(residual)), 10),
        "surplus": surplus,
        "saving": admission - score,
        "producer": producer,
        "residual": residual,
        "end_paths": newpaths,
        "added": added,
    }


def prior(root):
    path = root.parent / OLD
    sparse = {r["case"]: r for r in read_rows(path / "paired/cuts/native.tsv")}
    broad = {
        r["case"]: r
        for r in read_rows(path / "panel/prefix.tsv")
        if r["arm"] == "shared"
    }
    rows = []
    for r in read_rows(path / "paired/cuts/witness.tsv"):
        if r["same_bytes"] != "1":
            continue
        c = r["case"]
        for arm, folder, score, work in (
            (
                "thin",
                path / "paired/cuts/continuation" / c / "run",
                sparse[c]["job2"],
                sparse[c]["producer"],
            ),
            (
                "broad",
                path / "panel/branches" / c / "shared/step0/run",
                broad[c]["score"],
                broad[c]["producer_work"],
            ),
        ):
            snap = folder / "grammar-000002"
            rows.append(
                {
                    "case": c,
                    "arm": arm,
                    "snapshot": str(snap),
                    "witness": str(snap / "witness.pb"),
                    "folder": str(folder),
                    "job2": score,
                    "producer": work,
                    "admission": sparse[c]["admission"],
                }
            )
    require(len(rows) == 90, "prior sample")
    return rows


def extract(rows, seed):
    started = time.process_time()
    results = []
    for c in sorted({r["case"] for r in rows}):
        x = ft.data(f"literal-{seed}/{c}")
        g = Landscape(x)
        subset = [r for r in rows if r["case"] == c and r["arm"] in ("thin", "broad")]
        require(len(subset) == 2, "missing paired arm")
        cache = {}
        for r in sorted(subset, key=lambda s: s["arm"], reverse=True):
            path = Path(r["snapshot"])
            wit = Path(r["witness"])
            key = digest(wit)
            if "sha256" in r:
                require(
                    key == r["sha256"] and digest(path / "COMMIT.txt") == r["commit"],
                    "stale opening",
                )
            if key not in cache:
                w, _, value = snapshot(wit)
                require(value == g.score(w) == int(r["admission"]), "score mismatch")
                cache[key] = trials(x, g, w), rights(native(wit), g.names)
            rights0 = rights(native(path / "source.pb"), g.names)
            data = probe(rights0, *cache[key])
            if "paths" in r:
                require(int(r["paths"]) == data["paths"], "structural count mismatch")
            y = {}
            if seed == TRAIN:
                y = outcomes(
                    Path(r["folder"]),
                    data["paths"],
                    int(r["admission"]),
                    g.names,
                    int(r["job2"]),
                    int(r["producer"]),
                )
            results.append(
                {
                    "case": c,
                    "arm": r["arm"],
                    "witness": key,
                    "bank": digest(path / "source.pb"),
                    "debt": r.get("debt", ""),
                    "admission": r["admission"],
                    **data,
                    **y,
                }
            )
    print(seed, len(results), time.process_time() - started, flush=True)
    return results


def contrast(a):
    require(len(a) % 2 == 0, "pairs")
    return a - np.repeat(a.reshape(len(a) // 2, 2, -1).mean(axis=1), 2, axis=0)


FEATURES = (
    "paths",
    "edges",
    "winner_overlap",
    "probes",
    "gain",
    "first",
    "next",
    "join",
    "joined",
    "access",
    "kernel",
    "peak",
    "n0",
    "n1",
    "n2",
    "n3",
)


def design(rows):
    for i in range(0, len(rows), 2):
        a, b = rows[i : i + 2]
        require(
            a["arm"] == "thin" and b["arm"] == "broad" and a["case"] == b["case"],
            "unmatched pair",
        )
    return contrast(np.log1p(np.array([[float(r[k]) for k in FEATURES] for r in rows])))


def forecasts(train, held):
    tx, hx = map(design, (train, held))
    y = contrast(np.array([[float(r[k]) for k in TARGETS] for r in train]))
    modes = {
        mode: contrast(scores(tx, y, hx, mode=mode, groups=[r["case"] for r in train]))
        for mode in MODELS
    }
    for t, name in enumerate(TARGETS):
        for mode, values in modes.items():
            for r, p in zip(held, values[:, t], strict=True):
                r[mode + "_" + name] = round(float(p), 10)
    return held


def run(root, training, check):
    out = root / "signal"
    archive = root.parent / OLD
    if training:
        data = extract(prior(root), TRAIN)
        dst = out / "train.tsv"
        table(dst, data, check=check or dst.exists())
        return
    roster = root / "rights/roster.tsv"
    train = out / "train.tsv"
    data = forecasts(read_rows(train), extract(read_rows(roster), TEST))
    dst = out / "predictions.tsv"
    table(dst, data, check=check or dst.exists())
    files = [
        out / "plan.json",
        roster,
        train,
        dst,
        Path(__file__),
        Path(__file__).with_name("memory_shared.py"),
        Path(__file__).with_name("bundles_probe_gate.py"),
        archive / "paired/cuts/native.tsv",
        archive / "paired/cuts/witness.tsv",
        archive / "panel/prefix.tsv",
    ]
    seal(out / "lock.json", files, check)
    print("locked", digest(out / "lock.json"), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--train", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.train, args.check)
