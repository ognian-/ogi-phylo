"""Prefix-only proposals on covering LP faces. No proposal is a proof."""

import argparse
import csv
import json
import time
from pathlib import Path

import numpy as np
from foundry_face import Game, require
from memory_carry import digest
from memory_shared import history_features, scores
from scipy.sparse import eye
from scipy.sparse.linalg import splu

LEARNED = ("direct", "spectral", "residual", "shuffle")
POLICIES = ("rule", "history", "contact", *LEARNED, "coherent")
QUOTA = 24
TRAIN = "d1"
EPS = 1e-8


def order(ids, scores):
    require(np.isfinite(scores[ids]).all(), "nonfinite scores")
    return ids[np.argsort(-scores[ids], kind="stable")]


def sketch(matrix, paid, free, seed=42, width=32):
    """Random probes of the affine tangent space allowed by a fixed dual."""
    block = matrix[:, free].tocsr()
    hard = block[paid]
    length = np.sqrt(hard.multiply(hard).sum(axis=1).A.ravel())
    hard = hard.multiply((1 / np.maximum(length, 1e-12))[:, None]).tocsr()
    probe = np.random.default_rng(seed).standard_normal((block.shape[1], width))
    if len(paid):
        h = (hard @ hard.T + 1e-11 * eye(len(paid))).tocsc()
        probe -= hard.T @ splu(h).solve(hard @ probe)
    return (block @ probe) / np.sqrt(width)


def pair_rank(ids, point, projected, rigidity):
    """Reserve singleton coverage. Seek pairs whose signed demands survive motion."""
    n = len(point)
    anchors = rigidity[point[rigidity] > EPS][:128]
    picked = list(rigidity[:8])
    if len(anchors):
        norm2 = (projected**2).sum(axis=1)
        # Compare equally weighted rows after scaling by the largest coefficient.
        # The second member can have a negative deficit. Never clip first.
        eligible = np.zeros(n, bool)
        eligible[ids] = True
        eligible[picked] = False
        candidates = []
        for i in range(0, len(anchors), 16):
            chunk = anchors[i : i + 16]
            gram = projected @ projected[chunk].T
            length = np.sqrt(np.maximum(0, norm2[:, None] + norm2[chunk] + 2 * gram))
            combined = (point[:, None] + point[chunk]) / (length + 2e-4)
            # A useful complement must exceed the stronger singleton.
            single = point / (np.sqrt(norm2) + 1e-4)
            combined -= np.maximum(single[:, None], single[chunk])
            combined[~eligible] = -np.inf
            combined[gram >= 0] = -np.inf
            for j, a in enumerate(chunk):
                choices = np.argsort(-combined[:, j], kind="stable")[:3]
                for b in choices:
                    gain = combined[b, j]
                    if gain > 0:
                        candidates.append((-gain, int(a), int(b)))
        for _, a, b in sorted(candidates):
            if b in picked:
                continue
            if a not in picked:
                if len(picked) >= QUOTA - 1:
                    continue
                picked.append(a)
            picked.append(b)
            if len(picked) >= QUOTA:
                break
    return np.array(list(dict.fromkeys([*picked, *rigidity])), dtype=np.int64)


def observe(game, active, point, mass, prior):
    t = time.process_time()
    b = game.bank
    ids = np.setdiff1d(game.ids, active)
    s = (b.rhs - b.rows @ point) / game.scale
    rule = order(ids, s)
    rule_time = time.process_time() - t
    t = time.process_time()
    responses = np.column_stack([*prior, s])
    hist = order(ids, np.maximum(responses, 0).sum(axis=1))
    history_time = rule_time + time.process_time() - t
    t = time.process_time()
    cost = (np.arange(b.columns) < b.sites).astype(float)
    reduced = cost - b.rows.T @ mass
    require(
        reduced.min() >= -1e-6 and np.max(np.abs(mass[ids]), initial=0) < EPS,
        "current dual",
    )
    free = reduced < 1e-7
    paid = np.flatnonzero(mass > EPS)
    d = b.rows.multiply((1 / game.scale)[:, None]).tocsr()
    projected = sketch(d, paid, free)
    norm = np.linalg.norm(projected, axis=1)
    rigid = s / (norm + 1e-4)
    contact = order(ids, rigid)
    contact_time = rule_time + time.process_time() - t
    t = time.process_time()
    coherent = pair_rank(ids, s, projected, contact)
    pair_time = contact_time + time.process_time() - t
    t = time.process_time()
    # Row counts, signs and geometric features remain available on zero-deficit rows.
    width = np.diff(d.indptr)
    features = np.column_stack(
        (
            np.log1p(width),
            np.log1p(game.scale),
            np.log1p(b.rhs / game.scale),
            np.log1p(abs(d) @ cost),
            np.log1p(abs(d) @ free.astype(float)),
            np.log1p(abs(d) @ (point > EPS).astype(float)),
            np.log1p(abs(d) @ np.maximum(reduced, 0)),
            np.log1p(abs(d) @ point.clip(min=0)),
            np.log(norm + 1e-4),
            np.arcsinh(rigid),
            s > EPS,
            np.abs(s) <= EPS,
            history_features(responses, tolerance=EPS),
        )
    )
    features_time = contact_time + history_time - rule_time + time.process_time() - t
    times = {
        "rule": rule_time,
        "history": history_time,
        "contact": contact_time,
        "coherent": pair_time,
    }
    ranks = {"rule": rule, "history": hist, "contact": contact, "coherent": coherent}
    return features, ranks, times, s, features_time


def training(features, ranks, step, positive, weights):
    """All support, hard negatives from all heuristics and uniform background."""
    ids = ranks["rule"]
    require(len(positive) > 0 and np.isin(positive, ids).all(), "target outside pool")
    rng = np.random.default_rng(81471 + step)
    subset = np.unique(
        np.concatenate(
            [positive, rng.permutation(ids)[:256], *[v[:64] for v in ranks.values()]]
        )
    )
    take = np.isin(subset, positive)
    y = np.zeros(len(subset))
    y[np.searchsorted(subset, positive)] = 0.5 + 0.5 * weights
    w = np.where(take, 0.25 / take.sum(), 0.75 / max(1, (~take).sum()))
    return {
        "X": features[subset],
        "Y": y,
        "weights": w,
        "groups": np.full(len(subset), step),
    }


def fit(data):
    return {k: np.concatenate([r[k] for r in data]) for k in data[0]}


def forecast(game, frame, history, data):
    features, ranks, times, s, setup = observe(game, *frame, history)
    ids = np.sort(ranks["rule"])
    for mode in LEARNED:
        if data:
            t = time.process_time()
            score = scores(**fit(data), held=features[ids], mode=mode)
            ranks[mode] = ids[np.argsort(-score, kind="stable")]
            times[mode] = setup + time.process_time() - t
        else:
            ranks[mode] = ranks["contact"]
            times[mode] = times["contact"]
    for k in POLICIES:
        require(np.array_equal(np.sort(ranks[k]), ids), "ranking not permutation")
    return features, ranks, times, s


def run(root, case, check=False):
    started = time.process_time()
    home, out = root / "face" / case, root / "signal" / case
    train = root / "signal" / TRAIN / "model.npz"
    data = [] if case == TRAIN else [dict(np.load(train))]
    require((home / "trajectory.json").is_file(), "incomplete input")
    game = Game(home / "bank.txt")
    load_time = time.process_time() - started
    out.mkdir(exist_ok=True, parents=True)
    records, prior, pins = [], [], {}
    paths = sorted(home.glob("frame-*.npz"))
    for j, path in enumerate(paths):
        assert path.name == f"frame-{j:03}.npz"
        with np.load(path) as raw:
            frame = tuple(raw[k] for k in ("active", "x", "mass"))
            features, ranks, times, s = forecast(game, frame, prior, data)
            prior.append(s)
            for k in POLICIES:
                records.append(
                    {
                        "case": case,
                        "frame": j,
                        "policy": k,
                        "ids": ",".join(map(str, ranks[k][:QUOTA])),
                        "cpu_seconds": times[k],
                    }
                )
            if case == TRAIN:
                base = {k: ranks[k] for k in ("rule", "history", "contact", "coherent")}
                data.append(training(features, base, j, raw["bundle"], raw["weights"]))
            pin = out / f"ranks-{j:03}.npz"
            if check:
                with np.load(pin) as old:
                    require(
                        all(np.array_equal(old[k], v) for k, v in ranks.items()),
                        "rank drift",
                    )
            else:
                np.savez_compressed(pin, **ranks)
            pins[j] = {"input": digest(path), "ranks": digest(pin)}
        print(case, j, round(time.process_time() - started, 3), flush=True)
    if case == TRAIN:
        if not check:
            np.savez(train, **fit(data))
        require(
            all(np.array_equal(np.load(train)[k], v) for k, v in fit(data).items()),
            "training drift",
        )
    dst = out / "frames.tsv"
    if not check:
        tmp = dst.with_suffix(".tmp")
        with tmp.open("w") as stream:
            tab = csv.DictWriter(
                stream,
                fieldnames=("case", "frame", "policy", "ids", "cpu_seconds"),
                delimiter="\t",
            )
            tab.writeheader()
            tab.writerows(records)
        tmp.rename(dst)
    with dst.open() as stream:
        old = list(csv.DictReader(stream, delimiter="\t"))
        for r, v in zip(old, records, strict=True):
            require(
                all(r[k] == str(v[k]) for k in v if k != "cpu_seconds"),
                "manifest drift",
            )
    source = Path(__file__)
    seal = {
        "case": case,
        "train": TRAIN,
        "quota": QUOTA,
        "source": digest(source),
        "shared": digest(source.with_name("memory_shared.py")),
        "bank": digest(home / "bank.txt"),
        "model": digest(train),
        "picks": digest(dst),
        "load_cpu": load_time,
        "total_cpu": time.process_time() - started,
        "frames": pins,
    }
    if check:
        old = json.loads((out / "freeze.json").read_text())
        for field in (
            "case",
            "train",
            "quota",
            "source",
            "shared",
            "bank",
            "model",
            "picks",
        ):
            require(seal[field] == old[field], "pin drift")
        require(json.loads(json.dumps(pins)) == old["frames"], "frame drift")
    else:
        (out / "freeze.json").write_text(json.dumps(seal, indent=2) + "\n")
    print(case, "done", len(records), time.process_time() - started, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("cases", nargs="+", choices=("d1", "d3", "d4", "d7", "d10"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for case in args.cases:
        run(args.root, case, args.check)
