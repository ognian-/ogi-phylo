"""Reconstruct the outcomes of decisions from saved future-blind forecasts."""

import argparse
import csv
import json
from pathlib import Path

import numpy as np
from adapt_history import arms, slots, targets
from adapt_history_fit import MODELS, load, plan
from adapt_history_frames import SEQUENCES
from d1_contacts import digest
from flow_natural import price
from qualify_joint import require, table
from response_history import opportunity, uniform_top
from response_history_ties import discount


def check_labels(src, nxt, f, y):
    # The earlier slow scorer uses all subset prices and both transport directions.
    for (a, b), labels in zip(f["pairs"], y, strict=True):
        forward, _ = opportunity(src, nxt, a, b)
        reverse, _ = opportunity(src, nxt, b, a)
        require(
            forward == labels[0] and min(forward, reverse) == labels[1],
            "sparse transport",
        )


def check_forecasts(source, pairs, actions):
    for (a, b), now, pulse in zip(pairs, actions[0], actions[2], strict=True):
        require(
            source.base
            - source.g1.get(a, 0)
            - min(price(r, (a, b)) for r in source.rows.values())
            == now[0],
            "baseline gain",
        )
        d = discount(source, a, b)
        e = np.minimum(d, discount(source, b, a))
        targets = [d.mean(), e.mean(), (d > 0).mean(), (e > 0).mean()]
        require(
            np.allclose(targets, pulse, rtol=0, atol=1e-9), "perturbation discrepancy"
        )


def choose(score, value, primary=None):
    if primary is not None:
        key = primary == primary.max()
        return choose(score[key], value[key])
    return uniform_top(score, 1) @ value


def outcomes(f, y, actions, packages):
    a, b = f["ix"]
    start = 0
    pair_y = np.maximum(y[a, 0], y[b, 0])
    rows = []
    for group in f["groups"]:
        first = y[group, 0]
        sz = len(group)
        span = slice(start, start + sz * (sz - 1) // 2)
        start = span.stop
        for m, name in enumerate(MODELS):
            one = actions[m, group, 0]
            one_chosen = choose(one, first)
            one_tied = choose(one, first, actions[2, group, 0])
            chosen = one_chosen
            tied = one_tied
            if sz > 1:
                chosen = choose(packages[m, span], pair_y[span])
                tied = choose(packages[m, span], pair_y[span], packages[2, span])
            rows.append(
                {
                    "method": name,
                    "offers": sz,
                    "variable": int(first.min() != first.max()),
                    "best": first.max(),
                    "single": one_chosen,
                    "pair": chosen,
                    "break_single": one_tied,
                    "break_pair": tied,
                }
            )
    require(start == len(a), "group span")
    return rows


def metrics(f, y, a, b):
    rows = outcomes(f, y, a, b)
    i, j = f["ix"]
    two = np.maximum(y[i, 0], y[j, 0])
    for m, name in enumerate(MODELS):
        panel = [v for v in rows if v["method"] == name]
        errors = (a[m] - y) ** 2
        # The variation target charges for preserving a response one step longer.
        delta = y[:, 0] - a[0, :, 0]
        yield dict(
            method=name,
            actions=len(y),
            pairs=len(i),
            hits=y[:, 2].sum(),
            strict=y[:, 3].sum(),
            changed=int((delta != 0).sum()),
            variation=np.abs(delta).sum(),
            gain_ss=errors[:, 0].sum(),
            excess_ss=errors[:, 1].sum(),
            hit_brier=errors[:, 2].sum(),
            strict_brier=errors[:, 3].sum(),
            package_ss=np.sum((b[m] - two) ** 2),
            menus=len(panel),
            **{
                k: sum(v[k] for v in panel)
                for k in (
                    "variable",
                    "single",
                    "pair",
                    "break_single",
                    "break_pair",
                    "best",
                )
            },
        )


def report(base, folder, out):
    expected = json.loads((base / "lock.json").read_text())
    require(
        expected == dict(plan(), coefficients=digest(base / "coeff.npz")),
        "driver changed",
    )
    out.mkdir()
    details = []
    coverage = []
    with (folder / "predictions.tsv").open() as stream:
        hashes = {r["frame"]: r for r in csv.DictReader(stream, delimiter="\t")}
    for path, seq in SEQUENCES.items():
        for t in range(1, len(seq) - 1):
            tag = f"{path}{t}"
            archive = folder / f"{tag}.npz"
            h = hashes.pop(tag)
            require(
                h["source"] == digest(base / "frames" / f"{tag}.json")
                and h["sha"] == digest(archive),
                "changed forecast",
            )
            src = load(base, path, t)
            pairs = arms(src)
            groups, ix = slots(src, pairs)
            f = {"pairs": pairs, "groups": groups, "ix": ix}
            with np.load(archive) as v:
                require(
                    np.array_equal(pairs, v["arms"]) and np.array_equal(ix, v["pairs"]),
                    "action order mismatch",
                )
                a, b = v["action"], v["package"]
            check_forecasts(src, pairs, a)
            for horizon in (1, 2):
                k = t + horizon
                if k >= len(seq):
                    continue
                dst = load(base, path, k)
                y = targets(src, dst, f)
                check_labels(src, dst, f, y)
                with (out / f"{tag}-{horizon}.npz").open("xb") as sock:
                    np.savez(sock, arms=np.array(pairs), labels=y)
                key = {
                    "lane": path,
                    "step": t,
                    "horizon": horizon,
                    "arrival": seq[t + 1 : k + 1],
                }
                details.extend(dict(key, **r) for r in metrics(f, y, a, b))
                coverage.append(
                    dict(
                        key,
                        base=src.base,
                        after=dst.base,
                        root_count=len(src.rows),
                        active=len(pairs),
                        anchors=len(groups),
                        strict=int(y[:, 3].sum()),
                        helpful=int(y[:, 2].sum()),
                        future_sha=digest(base / "frames" / f"{path}{k}.json"),
                    )
                )
    require(not hashes, "unscored forecast")
    table(out / "details.tsv", details)
    table(out / "coverage.tsv", coverage)
    result = []
    for horizon in (1, 2):
        for lane in ["all", *SEQUENCES]:
            for method in MODELS:
                rows = [
                    r
                    for r in details
                    if r["horizon"] == horizon
                    and r["method"] == method
                    and lane in ["all", r["lane"]]
                ]
                total = {k: sum(r[k] for r in rows) for k in list(rows[0])[5:]}
                n = total["actions"]
                result.append(
                    dict(
                        horizon=horizon,
                        lane=lane,
                        method=method,
                        brier=total["hit_brier"] / n,
                        mse=total["gain_ss"] / n,
                        excess_brier=total["strict_brier"] / n,
                        excess_mse=total["excess_ss"] / n,
                        package_mse=total["package_ss"] / total["pairs"],
                        **total,
                    )
                )
    table(out / "summary.tsv", result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--forecasts", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    report(
        args.archive,
        args.forecasts or args.archive / "forecasts",
        args.out or args.archive / "report",
    )


if __name__ == "__main__":
    main()
