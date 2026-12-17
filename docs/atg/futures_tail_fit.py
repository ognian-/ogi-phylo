"""Fit and seal a signed price correction on historical forced policy pairs."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import ledger, require
from stitches_rights import owner, save

SCALE = 10**6
FIELDS = ("gain", "repair_strict", "repair_open", "repair_quotes", "debit")
MODES = ("0100", "0111")


def probe(folder):
    run = Path(folder) / "run"
    searches = [e for e in ledger(run) if e["event"] == "search"][:2]
    require(len(searches) == 2, "two probes")
    probes = []
    for i, search in enumerate(searches):
        require(
            search["cursor"] == i and search["dir"] == f"search-{i:06d}", "probe order"
        )
        log = ledger(run / search["dir"])
        transitions = [e for e in log if e["event"] == "cursor"]
        jobs = [e for e in log if e["event"] == "enrichment-job"]
        require(len(jobs) == len(transitions) <= 2, "missing job")
        values = []
        for t, j in zip(transitions, jobs, strict=True):
            require(
                t["index"] == i and t["before"] == j["input_TOTAL"] >= t["after"],
                "job owner",
            )
            values.append(
                [t["before"] - t["after"], *(j.get(k, 0) for k in FIELDS[1:])]
            )
        require(sum(v[0] for v in values) == search["cursor_gain"], "price movement")
        probes.append((search["cursor_after"], values))
    return probes


def features(pair):
    (a, x), (b, y) = pair
    if len(x) != 2 or len(y) != 2:
        return None
    diff = np.array([a - b, *((np.array(x) - np.array(y)).T.ravel())], dtype=np.int64)
    return np.clip(diff, -SCALE, SCALE)


def coefficients(x, y, count):
    # Regularize toward the measured post-probe advantage, no prior shift.
    data = x[:, :count].astype(float)
    center = data.mean(axis=0)
    scale = np.maximum(1, data.std(axis=0))
    z = (data - center) / scale
    residual = y - x[:, 0]
    slopes = np.linalg.solve(z.T @ z + 32 * np.eye(count), z.T @ residual) / scale
    bias = residual.mean() - slopes @ center
    slopes[0] += 1
    w = np.rint(SCALE * np.array([bias, *slopes, *([0] * (11 - count))])).astype(
        np.int64
    )
    require(w.shape == (12,) and max(abs(w)) <= 10**9, "weight bounds")
    return "v1," + ",".join(map(str, w))


def fit(study, check):
    root = study / "tail"
    train = root / "train"
    verify_pins(train / "dispatch.json")
    rows = {(*owner(r), r["policy"]): r for r in read_rows(train / "runs.tsv")}
    inputs = [
        train / "dispatch.json",
        train / "runs.tsv",
        Path(__file__).resolve(),
        root / "protocol.json",
    ]
    panel = []
    for i in range(64):
        c = f"test-{i:03d}"
        a, b = [rows["base", c, p] for p in MODES]
        first = probe(a["folder"])
        require(
            first == probe(b["folder"]), "different observations for forced policies"
        )
        diff = features(first)
        require(diff is not None, "clipped training probes")
        for r in (a, b):
            run = Path(r["folder"]) / "run"
            inputs.extend(
                [
                    run / "LEDGER.jsonl",
                    run / "RESULT.json",
                    *(run / f"search-{s:06d}/LEDGER.jsonl" for s in (0, 1)),
                ]
            )
        panel.append(
            {
                "case": c,
                "observations": ",".join(map(str, diff)),
                "target": int(a["price"]) - int(b["price"]),
            }
        )
    x = np.array([list(map(int, r["observations"].split(","))) for r in panel])
    y = np.array([r["target"] for r in panel])
    rng = np.random.default_rng(7719464)
    placebo = y * rng.choice([-1, 1], len(y))
    models = [
        {"name": name, "token": coefficients(x, labels, k)}
        for name, k, labels in (
            ("forecast", 11, y),
            ("local", 3, y),
            ("shuffle", 11, placebo),
        )
    ]
    save(root / "training.tsv", panel, check)
    save(root / "models.tsv", models, check)
    seal(
        root / "model.json",
        [*inputs, root / "models.tsv", root / "training.tsv"],
        check,
    )
    print(models)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    fit(args.study.resolve(), args.check)
