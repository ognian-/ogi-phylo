"""Fresh E4 value of fixing the selected lagged local leverage rule."""

import argparse
import json
from pathlib import Path

import flow_confirm as confirm
import flow_predict as fp
import geo_grade as eg
import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check


def validate(root):
    base = root / "confirm"
    forecast = base / "predict"
    lock = json.loads((forecast / "freeze.json").read_bytes())
    for directory, key in [
        (root, "selection"),
        (forecast, "files"),
        (ep.SOURCE, "sources"),
    ]:
        ep.require_pins(directory, lock[key])
    check(fp.pin(root) == lock["panel"] and lock["plan"] == confirm.PLAN, "input drift")
    check(
        ep.sha((base / "physical/test.jsonl").read_bytes()) == lock["menu_sha256"],
        "different menu",
    )
    held = base / "actions/held"
    for f in ("choices.tsv", "freeze.json"):
        check((held / f).read_bytes() == (forecast / f).read_bytes(), "changed lock")
    cases = lock["cases"]
    check(len(cases) == len(set(cases)) == confirm.SIZE, "incomplete cohort")
    with np.load(forecast / "early.npz", allow_pickle=False) as data:
        early = data["early"]
    with np.load(forecast / "forecast.npz", allow_pickle=False) as data:
        direct = fp.choose(data["direct"][:, :, -1])
        choices = {k: fp.tie(direct, early, v[:, :, -1]) for k, v in data.items()}
    keys = eg.keyed(
        sp.read_rows(held / "choices.tsv"),
        ("case", "model"),
        [(c, k) for c in cases for k in choices],
    )
    for m, v in choices.items():
        check(
            [sp.ALL[i] for i in v] == [keys[c, m]["candidate_id"] for c in cases],
            "different decisions",
        )
    return cases, choices, early


def contrasts(cases, choices, early, rows):
    sets = [{sp.ALL[v[i]] for v in choices.values()} for i in range(len(cases))]
    selected = [
        (c, a)
        for c, group in zip(cases, sets, strict=True)
        if len(group) > 1
        for a in group
    ]
    lookup = eg.keyed(rows, ("case", "candidate_id"), selected)
    for i, c in enumerate(cases):
        if len(sets[i]) < 2:
            continue
        prices = set()
        prefixes = set()
        for a in sets[i]:
            r = lookup[c, a]
            check(
                int(r["ok"]) == int(r["complete"]) == 1 and int(r["jobs"]) == 4,
                "incomplete confirmation",
            )
            check(
                int(r["search4"]) == int(r["literal"]) == int(r["upper"])
                and int(r["upper"]) - int(r["floor"]) == int(r["gap"]) >= 0,
                "inconsistent certificate",
            )
            check(
                a != "hold"
                and int(r["prefix"]) - int(r["action"]) == early[i, sp.ALL.index(a)],
                "action mismatch",
            )
            prices.add(int(r["action"]))
            prefixes.add(r["prefix_sha"])
        check(len(prices) == len(prefixes) == 1, "unequal action prices or prefix")
    draw = np.random.default_rng(91282).integers(len(cases), size=(4000, len(cases)))
    out = []
    ledger = []
    for left, right in [
        ("svd1541", "direct"),
        ("raw1541", "direct"),
        ("svd1541", "raw1541"),
    ]:
        label = left + " vs " + right
        delta = []
        for i, c in enumerate(cases):
            a, b = (sp.ALL[choices[k][i]] for k in (left, right))
            row = {
                "contrast": label,
                "case": c,
                "left": a,
                "right": b,
                "changed": int(a != b),
            }
            for k in (*eg.STAGES, "literal", "gap", "work", "floor"):
                v = 0 if a == b else int(lookup[c, b][k]) - int(lookup[c, a][k])
                row[k] = -v if k == "floor" else v
            ledger.append(row)
            delta.append(row)
        effect = np.array([r["literal"] for r in delta])
        low, high = eg.interval(effect, draw)
        out.append(
            {
                "comparison": label,
                **{
                    k: sum(r[k] for r in delta)
                    for k in ("changed", *eg.STAGES, "literal", "gap", "work", "floor")
                },
                "wins": int(sum(effect > 0)),
                "losses": int(sum(effect < 0)),
                "low": low,
                "high": high,
                "drop_min": int(effect.sum() - effect.max()),
                "drop_max": int(effect.sum() - effect.min()),
            }
        )
    return out, ledger


def grade(root, verify):
    cases, choices, early = validate(root)
    src = root / "confirm/actions/held.tsv"
    summary = json.loads((src.parent / "held/SUMMARY.json").read_bytes())
    check(
        summary["errors"] == 0
        and summary["cases"] == len(cases)
        and summary["choices"] == ep.sha((src.parent / "held/choices.tsv").read_bytes())
        and summary["table"] == ep.sha(src.read_bytes()),
        "confirmation receipt",
    )
    rows = sp.read_rows(src)
    out, ledger = contrasts(cases, choices, early, rows)
    files = {"contrasts.tsv": ep.tsv(out), "effects.tsv": ep.tsv(ledger)}
    files["manifest.json"] = ep.encode(
        {
            "receipts": ep.pins(
                root,
                [
                    "confirm/actions/held.tsv",
                    "confirm/actions/held/SUMMARY.json",
                    "confirm/predict/freeze.json",
                ],
            ),
            "source": ep.pins(ep.SOURCE, ["flow_contrast.py"]),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(root / "confirm/grades", files, verify)
    print(files["contrasts.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    grade(args.run, args.verify)
