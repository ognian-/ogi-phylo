"""Prespecify a separate native quartet confirmation on the 64 new menus."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np

import next_policy as portfolio
import next_policy_prefix as prefix
from frontier_actions import digest, read, require, write
from next_confirm_fresh import SEED
from next_policy import ALL, CASES, model

TAGS = (
    "pure",
    "direct",
    "spectral",
    "shuffle",
    "raw",
    "quartet",
    "quartet_full",
    "direct_full",
)
PRIMARY = "Two-call Bellman. Pure job-4 slot minus quartet job-8 slot with five matching prices. Sum of checked job-eight scores over 64 held menus. Whole-founder percentile bootstrap 5000 draws seed 27092, 95%. Other contrasts descriptive."


def confirm(archive, check):
    q = archive / "confirm"
    root = q / "policy"
    meta = root / "prefix.json"
    if check or not meta.exists():
        with patch.object(prefix, "SEED", SEED):
            prefix.build(q, check)
    items = read(meta)["rows"]
    src = q / "paid"
    paid = read(src / "freeze.json")
    for f, h in paid["files"].items():
        require(digest(src / f) == h, "changed input")
    with (
        np.load(src / "prices.npz", allow_pickle=False) as prices,
        np.load(src / "quartet/prices.npz", allow_pickle=False) as quartet,
    ):
        weights, curves = portfolio.paths(prices)
        paths = quartet["quartet_path"]
        require(
            np.array_equal(prices["weights"], quartet["weights"])
            and np.array_equal(prices["codes"], quartet["codes"])
            and np.array_equal(paths[..., :3], curves["pure"]),
            "changed forecasts",
        )
        curves["quartet"] = np.rint(paths).astype(np.int64)
    hist = archive.parent / portfolio.HISTORY
    cost = portfolio.history(hist)
    pins = (
        meta,
        hist,
        q / "fresh/actions/held/PLAN.json",
        src / "freeze.json",
        src / "prices.npz",
        src / "quartet/prices.npz",
        archive / "final/install/bin/larch3",
    )
    lock = {
        "inputs": {str(p): digest(p) for p in pins},
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in (
                "next_confirm_policy",
                "next_policy",
                "next_slots",
                "next_policy_prefix",
                "next_confirm_fresh",
                "next_policy_choice",
            )
        },
        "primary": PRIMARY,
        "forecast": list(TAGS),
        "cases": CASES,
        "actions": ALL,
        "strategies": [
            "bellman2",
            "greedy2",
            "bellman3i",
            "fixed_pair",
            "single",
            "hold",
            "quoted",
        ],
        "models": {},
    }
    for i, (case, item) in enumerate(zip(CASES, items, strict=True)):
        require(
            case == item["case"]
            and [r["mass"] for r in item["rows"]] == weights[i].tolist(),
            "donors",
        )
        with patch.object(portfolio, "SEED", SEED):
            full = portfolio.fingerprints(item)
        for tag in TAGS:
            for name, slots in (("slot", full), ("plain", np.zeros_like(full))):
                payload = model(
                    curves[tag.removesuffix("_full")][i],
                    weights[i],
                    cost,
                    item["paths"],
                    slots,
                )
                if tag.endswith("_full"):
                    payload = payload.replace(
                        b"portfolio1 12 50 5 3\n", b"portfolio1 12 50 5 5\n", 1
                    )
                file = root / (tag + "-" + name) / (case + ".model")
                if not check and not file.exists():
                    file.parent.mkdir(exist_ok=True)
                    with file.open("xb") as f:
                        f.write(payload)
                require(file.read_bytes() == payload, "changed model")
                lock["models"][str(file.relative_to(root))] = digest(file)
    seal = root / "freeze.json"
    if not check:
        require(not seal.exists(), "preserve lock")
        write(seal, lock)
    require(read(seal) == lock, "changed lock")
    print("lock", digest(seal))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    confirm(args.archive.resolve(), args.check)
