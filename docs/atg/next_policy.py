"""Freeze prefix-only input files for native portfolio scheduling."""

import argparse
from fractions import Fraction
from pathlib import Path
from time import process_time_ns

import numpy as np

from frontier_actions import digest, read, require, write
from frontier_trials import data
from next_fresh import CASES, SEED
from next_slots import slot_signal
from survive_predict import ALL, read_rows

TAGS = ("pure", "direct", "spectral", "raw", "shuffle", "trajectory", "release", "law")
HISTORY = "atg-adapt.WyorJsxv/schedule/producer/actions/held.tsv"
POLICIES = ("greedy2", "bellman2", "greedy3", "bellman3", "greedy3i", "bellman3i")
PRIMARY = "Two-call Bellman. Direct paid model without slots minus same model with slots. Sum of checked witness scores across the 64 mixed founders. Whole-founder percentile bootstrap 5000 draws seed 27092, 95%. Other contrasts descriptive."


def history(path):
    charges = dict.fromkeys(ALL, 0)
    hits = dict.fromkeys(ALL, 0)
    rows = read_rows(path)
    require(
        len(rows) == 48 * 12
        and len({(r["case"], r["candidate_id"]) for r in rows}) == len(rows),
        "history",
    )
    for r in rows:
        a = r["candidate_id"]
        charges[a] += int(r["work"]) + (round(float(r["check_cpu"]) * 1e9) + 79) // 80
        hits[a] += bool(r["floor"])
    order = sorted(ALL, key=lambda a: -Fraction(hits[a], charges[a]))
    return [(charges[a], 1 + order.index(a)) for a in ALL]


def paths(prices):
    weights = prices["weights"]
    if np.allclose(weights.sum(1), 1):
        weights = weights * 120
    require(
        weights.shape == (64, 50) and np.allclose(weights, np.rint(weights)), "weights"
    )
    require((weights > 0).all() and np.allclose(weights.sum(1), 120), "mass")
    pure = prices["pure"][..., [0, 2, 4]]
    require(pure.shape == (64, 50, 12, 3), "wrong trajectories")
    out = {"pure": pure.astype(np.int64)}
    for tag in TAGS[1:]:
        v = prices[tag + "_path"]
        require(
            v.shape == (64, 50, 12, 5) and np.array_equal(v[..., :3], pure),
            "inconsistent prefix",
        )
        require(np.isfinite(v).all() and np.min(v) > 0, "invalid forecast")
        require(np.allclose(v[..., -1], prices[tag]), "different terminal prices")
        out[tag] = np.rint(v).astype(np.int64)
    return np.rint(weights).astype(np.int64), out


def fingerprints(item):
    x = data(f"literal-{SEED}/{item['case']}")
    unique = {}
    slots = []
    for r in item["rows"]:
        row = []
        for mask in r["slots"]:
            key = (r["part"], mask)
            if key not in unique:
                positions = [i for i in range(8) if mask & (1 << i)]
                unique[key] = slot_signal(x, r["part"], positions)
            row.append(unique[key])
        slots.append(row)
    require(
        0 not in unique.values() and len(set(unique.values())) == len(unique),
        "slot collision",
    )
    return np.array(slots, dtype=np.uint64)


def model(vals, w, cost, files, slots):
    def line(words):
        return " ".join(map(str, words))

    d, a, t = vals.shape
    rows = [line(("portfolio1", a, d, t, 3)), line(w)]
    for (price, rank), names in zip(cost, files, strict=True):
        require(all(len(s.split()) == 1 for s in names), "invalid filename")
        rows.append(line((price, rank, len(names), *names)))
    entries = np.concatenate([slots[:, :, None], vals.astype(np.uint64)], axis=-1)
    rows.extend(line(row) for row in entries.reshape(d * a, t + 1).tolist())
    return ("\n".join(rows) + "\n").encode("ascii")


def freeze(q, check):
    start = process_time_ns()
    root = q / "policy"
    fp = q / "paid/prices.npz"
    hist = q.parent / HISTORY
    prefix = root / "prefix.json"
    records = read(prefix)
    for k, v in records["inputs"].items():
        require(digest(Path(k)) == v, "changed prefix")
    paid = read(fp.parent / "freeze.json")
    require(
        paid["actions"] == ALL and paid["files"]["prices.npz"] == digest(fp),
        "paid forecasts",
    )
    priors = history(hist)
    with np.load(fp, allow_pickle=False) as prices:
        weights, forecasts = paths(prices)
    lock = {
        "inputs": {
            str(k): digest(k)
            for k in (
                prefix,
                fp,
                fp.parent / "freeze.json",
                hist,
                q / "fresh/actions/held/PLAN.json",
            )
        },
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in ("next_policy", "next_slots", "next_policy_prefix", "next_fresh")
        },
        "primary": PRIMARY,
        "forecast": list(TAGS),
        "strategies": list(POLICIES),
        "baselines": ["hold", "quoted", "single", "fixed_pair"],
        "cases": CASES,
        "actions": ALL,
        "costs": priors,
        "models": {},
    }
    for i, (case, item) in enumerate(zip(CASES, records["rows"], strict=True)):
        require(
            case == item["case"]
            and [r["mass"] for r in item["rows"]] == weights[i].tolist(),
            "donors",
        )
        full = fingerprints(item)
        for tag in TAGS:
            for name, slots in (("slot", full), ("plain", np.zeros_like(full))):
                payload = model(
                    forecasts[tag][i], weights[i], priors, item["paths"], slots
                )
                file = root / (tag + "-" + name) / (case + ".model")
                if not check:
                    file.parent.mkdir(exist_ok=True)
                    with file.open("xb") as f:
                        f.write(payload)
                require(file.read_bytes() == payload, "changed model")
                lock["models"][str(file.relative_to(root))] = digest(file)
    seal = root / "freeze.json"
    if not check:
        require(not seal.exists(), "preserve lock")
        write(seal, {**lock, "cpu_ns": process_time_ns() - start})
    stored = read(seal)
    print("lock", digest(seal), "CPU", stored.pop("cpu_ns") / 1e9)
    lock["costs"] = list(map(list, priors))
    require(stored == lock, "changed lock")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
