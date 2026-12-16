"""Exploratory paired cross-fit of differences between offers for the same founder."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from reach_spectral import GEOMETRY, menus
from reach_spectral_grade import interval, verify

MODELS = ("price", *GEOMETRY, "direct_nomask", "spectral_nomask", "published")
TARGETS = ("search4", "work", "utility")


def covariates(item, published, m):
    gain = int(item["data"]["before"]) - int(item["data"]["price"])
    if m == "price":
        return []
    if m == "published":
        return [
            gain,
            *[int(published[k]) for k in ("first", "second", "splits", "one", "two")],
        ]
    # Omit changed root, ambiguity, first-child flips, child ambiguity and
    # pairwise child conflicts while keeping all other scalar inputs.
    features = item["features"][m.removesuffix("_nomask")]
    if m.endswith("_nomask"):
        return [gain, *item["common"][:3], *[features[k] for k in (0, 1, 2, 5, 7, 8)]]
    return [gain, *item["common"], *features]


def center(x):
    return x - x.mean(axis=0)


def fit(x, y):
    # x, y are keyed by training founder. Center within each founder then
    # weight each founder's squared loss by 1, regardless of menu size.
    def stack(values):
        return np.vstack(
            [center(values[c]) / np.sqrt(len(values[c])) for c in sorted(x)]
        )

    design = stack(x)
    response = stack(y)
    scale = np.sqrt((design**2).sum(axis=0) / len(x))
    scale[scale < 1e-8] = 1
    z = design / scale
    return (
        np.linalg.solve(z.T @ z + 25 * np.eye(z.shape[1]), z.T @ response)
        / scale[:, None]
    )


def fold(c):
    return int(c.rsplit("-", 1)[1]) % 8


def crossfit(x, y):
    pred = {}
    for i in range(8):
        training = {c: x[c] for c in x if fold(c) != i}
        beta = fit(training, {c: y[c] for c in training})
        for c in x:
            if fold(c) == i:
                pred[c] = center(x[c]) @ beta
    return pred


def values(q, pins, actual):
    items = menus(q, pins, False)
    published = q / "spectral/published.tsv"
    f = q / "spectral/published.json"
    frozen = read(f)
    ep.require_pins(q, frozen["inputs"])
    require(digest(published) == frozen["published"], "changed published control")
    pins[str(f)] = digest(f)
    pub = extract(published, ("case", "method"))
    x = {m: {} for m in MODELS}
    y = {}
    for c, family in items.items():
        if not family:
            continue
        targets = []
        for a in family:
            score = int(pub[c, a]["quote"])
            require(score == int(family[a]["data"]["price"]), "quote")
            targets.append([score - actual[c, a]["search4"], actual[c, a]["work"]])
        y[c] = np.array(targets, float)
        for m in MODELS:
            x[m][c] = np.array(
                [covariates(r, pub[c, a], m) for a, r in family.items()], float
            )
    pred = {}
    for m in MODELS:
        estimates = crossfit(x[m], y)
        for c, v in estimates.items():
            for a, (gain, delta) in zip(items[c], v, strict=True):
                score = int(pub[c, a]["quote"]) - gain
                pred[c, a, m] = {
                    "search4": round(float(score), 8),
                    "work": round(float(delta), 8),
                    "utility": round(float(score + delta / 5), 8),
                }
    return pred


def choice(c, arms, m, target, pred):
    return min(arms, key=lambda a: (pred[c, a, m][target], a)) if arms else "ordinary"


def evaluate(group, actual, pred):
    rows = []
    for target in TARGETS:
        for m in MODELS:
            for c, arms in group.items():
                a = choice(c, arms, m, target, pred)
                r = actual[c, a]
                errors = np.array(
                    [pred[c, j, m][target] - actual[c, j][target] for j in arms]
                )
                loss = float(np.var(errors)) if arms else None
                best = min(actual[c, j][target] for j in (arms or ["ordinary"]))
                rows.append(
                    dict(
                        target=target,
                        model=m,
                        case=c,
                        fold=fold(c),
                        choice=a,
                        **{k: r[k] for k in TARGETS},
                        regret=round(r[target] - best, 8),
                        within_loss=loss,
                    )
                )
    return rows


def summary(rows, group):
    for target in TARGETS:
        part = {(r["case"], r["model"]): r for r in rows if r["target"] == target}
        for m in MODELS:
            choices = [part[c, m] for c in group]
            changed = [
                c for c in group if part[c, m]["choice"] != part[c, "direct"]["choice"]
            ]
            delta = [part[c, "direct"][target] - part[c, m][target] for c in group]
            lo, hi = interval(delta)
            yield {
                "target": target,
                "model": m,
                **{
                    k: round(sum(r[k] for r in choices), 8)
                    for k in (*TARGETS, "regret")
                },
                "within_mse": round(
                    float(
                        np.mean(
                            [
                                r["within_loss"]
                                for r in choices
                                if r["within_loss"] is not None
                            ]
                        )
                    ),
                    8,
                ),
                "vs_direct": round(sum(delta), 8),
                "changed": len(changed),
                "win": sum(d > 0 for d in delta),
                "tie": sum(d == 0 for d in delta) - len(group) + len(changed),
                "loss": sum(d < 0 for d in delta),
                "lo": lo,
                "hi": hi,
            }


def main(q, check):
    group, actual, _, _, pins = verify(q)
    pins[str(Path(__file__))] = digest(Path(__file__))
    pins[str(Path(__file__).with_name("reach_spectral_grade.py"))] = digest(
        Path(__file__).with_name("reach_spectral_grade.py")
    )
    pred = values(q, pins, actual)
    rows = evaluate(group, actual, pred)
    out = {
        "predictions.tsv": ep.tsv(
            [
                {"case": c, "method": a, "model": m, "fold": fold(c), **v}
                for (c, a, m), v in pred.items()
            ]
        ),
        "choices.tsv": ep.tsv(rows),
        "summary.tsv": ep.tsv(list(summary(rows, group))),
    }
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(q / "spectral/crossfit", out, check)
    print(ep.sha(out["check.json"]))
    print(out["summary.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
