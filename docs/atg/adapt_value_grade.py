"""Descriptive equal-call replay of locked feedback trees on complete slates."""

import argparse
import csv
import io
from pathlib import Path

import numpy as np
from adapt_value_lock import (
    ACTIONS,
    MODES,
    PRIOR,
    RULES,
    encode,
    inputs,
    publish,
    read,
    require,
    sha,
)


def table(rows):
    fp = io.StringIO()
    writer = csv.DictWriter(fp, list(rows[0]), delimiter="\t", lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return fp.getvalue().encode()


def apply(policy, get, terminal=False):
    """Supply the next observed trajectory only after selecting its action."""
    if "fixed" in policy:
        return policy["fixed"], False
    node = policy["tree"]
    selected = []
    while node:
        action, edges = node
        require(action not in selected, "duplicate purchase")
        selected.append(action)
        scores = get(action)
        wanted = scores[-1:] if terminal else scores
        match = [child for key, child in edges if key == wanted]
        if not match:
            return selected, True
        require(len(match) == 1, "ambiguous feedback")
        node = match[0]
    return selected, False


def outcome(entry, rule, observed, menu, support):
    plan = entry["plans"][rule]
    choices, absent = apply(plan, observed.__getitem__, rule == "terminal")
    require(0 < len(choices) <= entry["cap"], "call budget")
    selected = [menu[a] for a in choices]
    score = min(int(r["literal"]) for r in selected)
    best = min(int(r["literal"]) for r in menu.values())

    def lower(rows):
        return max((int(r["floor"]) for r in rows if r["floor"]), default=-1)

    return {
        "case": entry["case"],
        "cap": entry["cap"],
        "rule": rule,
        "forecast_regret_n": plan["loss"] - entry["floor"],
        "forecast_calls_n": plan["calls"],
        "states": plan.get("states", 0),
        "actions": ",".join(choices),
        "calls": len(choices),
        "score": score,
        "best": best,
        "gap": score - best,
        "miss": int(score != best),
        "unmatched": int(absent),
        "off_menu": int(not support),
        "no_floor": int(lower(selected) < 0),
        "lost_floor": int(lower(selected) < lower(menu.values())),
        "work": sum(int(r["work"]) for r in selected),
        "check_ns": sum(round(float(r["check_cpu"]) * 1e9) for r in selected),
    }


def total(rows):
    first = rows[0]
    keys = [k for k in first if k not in ("case", "cap", "rule", "actions")]
    summed = {k: sum(r[k] for r in rows) for k in keys}
    return {
        "cap": first["cap"],
        "rule": first["rule"],
        "cases": len(rows),
        "forecast_regret": round(summed["forecast_regret_n"] / 120, 6),
        "forecast_calls": round(summed["forecast_calls_n"] / 120, 6),
        "max_states": max(r["states"] for r in rows),
        **summed,
    }


def paired(base, trial):
    require([r["case"] for r in base] == [r["case"] for r in trial], "pairing")
    out = {
        "cap": base[0]["cap"],
        "base": base[0]["rule"],
        "trial": trial[0]["rule"],
        "different_first": sum(
            x["actions"].split(",")[0] != y["actions"].split(",")[0]
            for x, y in zip(base, trial, strict=True)
        ),
        "model_wins": sum(
            x["forecast_regret_n"] > y["forecast_regret_n"]
            for x, y in zip(base, trial, strict=True)
        ),
        "wins": sum(x["score"] > y["score"] for x, y in zip(base, trial, strict=True)),
        "losses": sum(
            x["score"] < y["score"] for x, y in zip(base, trial, strict=True)
        ),
    }
    rng = np.random.default_rng(761079)
    picks = rng.integers(len(base), size=(5000, len(base)))
    for k in ("score", "calls", "work", "lost_floor"):
        gain = np.array([x[k] - y[k] for x, y in zip(base, trial, strict=True)])
        lo, hi = np.quantile(gain[picks].sum(1), [0.025, 0.975])
        out.update(
            {
                k + "_saving": int(gain.sum()),
                k + "_lo": round(float(lo), 3),
                k + "_hi": round(float(hi), 3),
            }
        )
    return out


def evaluate(root, cohort, panel, check):
    directory = root / "value" / cohort
    manifest = read(directory / "freeze.json")
    path = directory / "policies.json"
    require(sha(path) == manifest["policy"], "changed policies")
    for f, h in manifest["inputs"].items():
        require(sha(root.parent / f) == h, "changed input")
    for f, h in manifest["files"].items():
        require(sha(Path(__file__).with_name(f)) == h, "changed solver")
    source = root if cohort == "fresh" else root.parent / PRIOR
    outcomes = source / "schedule" / panel / "actions/held.tsv"
    with outcomes.open() as handle:
        raw = list(csv.DictReader(handle, delimiter="\t"))
    entries = [r for r in read(path) if r["panel"] == panel]
    menu = {(r["case"], r["candidate_id"]): r for r in raw}
    require(
        len(menu) == len(raw) == len(entries) * len(ACTIONS) // 2, "incomplete menu"
    )
    _, _, previews, _ = inputs(root, cohort)
    forecast_steps, reveal = MODES[panel]
    names = ("arrival", "search1", "search2", "search3", "search4")
    rows = []
    for entry in entries:
        case = entry["case"]
        slate = {a: menu[case, a] for a in ACTIONS}
        require(
            all(r["literal"] == r["score"] == r["search4"] for r in slate.values())
            and len({r["prefix_sha"] for r in slate.values()}) == 1,
            "score or owner mismatch",
        )
        observed = {a: [int(r[names[k]]) for k in reveal] for a, r in slate.items()}
        forecast = previews[int(case.split("-")[1])][:, :, forecast_steps]
        support = np.any(
            np.all(forecast == np.array(list(observed.values())), axis=(1, 2))
        )
        for rule in RULES:
            rows.append(outcome(entry, rule, observed, slate, support))
    totals = []
    comparisons = []
    for cap in (2, 3):
        policies = {
            k: [r for r in rows if r["rule"] == k and r["cap"] == cap] for k in RULES
        }
        for k, r in policies.items():
            totals.append(total(r))
            if k != "trajectory":
                comparisons.append(paired(r, policies["trajectory"]))
    files = {
        "cases.tsv": table(rows),
        "totals.tsv": table(totals),
        "paired.tsv": table(comparisons),
    }
    dest = directory / panel
    dest.mkdir(exist_ok=True)
    for k, payload in files.items():
        publish(dest / k, payload, check)
    pins = {
        "outcomes": sha(outcomes),
        "freeze": sha(directory / "freeze.json"),
        "grade": sha(Path(__file__)),
        "results": {k: sha(dest / k) for k in files},
    }
    publish(dest / "replay.json", encode(pins), check)
    print(cohort, panel, sha(dest / "replay.json"))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("panel", choices=MODES)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    evaluate(args.archive.resolve(), args.cohort, args.panel, args.check)
