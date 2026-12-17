"""One decision at a time from the supplied paid records and previous cohort."""

from pathlib import Path

import frontier_trials as ft
from bundles_clock_data import Physical, state
from frontier_actions import require
from preserve_race_model import (
    ARMS,
    CAPS,
    CASES,
    METHODS,
    MODELS,
    SEED,
    apply,
    examples,
    priority,
    requests,
)


def training(t):
    """Load historical examples only. Reuse this return value for a batch of founders."""
    return examples(Path(t).resolve().parent / "atg-bundles.I7Sm4FPE")


def quote(case, cap, method, rows, bootstrap, train):
    """Return one purchase instruction given only a contiguous, already paid prefix."""
    require(case in CASES and method in METHODS and cap in CAPS, "unregistered action")
    require(tuple(rows) == ARMS[: len(rows)], "invalid purchase sequence")
    if not rows:
        return {"action": "open", "arm": ARMS[0], "forecasts": []}
    k = len(rows)
    forecasts = []
    if method in MODELS:
        items = list(requests(case, rows, int(bootstrap), cap))
        forecasts = [r for r in apply(train, items) if r["method"] == method]
        for r in forecasts:
            if r["action"] == "open" and r["buy"]:
                return {"action": "open", "arm": r["arm"], "forecasts": forecasts}
    elif k < (2 if method == "fixed" else 4):
        return {"action": "open", "arm": ARMS[k], "forecasts": []}
    first, *others = priority(rows)
    if method == "fixed":
        first, parent = ARMS[:2]
    elif method == "price":
        parent = others[0]
    else:
        accepted = [r for r in forecasts if r["action"] == "retain" and r["buy"]]
        parent = max(accepted, key=lambda q: q["gain"])["arm"] if accepted else ""
    return {
        "action": "continue",
        "incumbent": first,
        "parent": parent,
        "forecasts": forecasts,
    }


def policy(t, case, cap, method, paid, bootstrap, train):
    """paid is an ordered list of completed purchase() records. t locates no fresh data here."""
    del t
    require(len(paid) <= len(ARMS), "too many purchases")
    rows = {}
    if paid:
        g = Physical(ft.data(f"literal-{SEED}/{case}"))
        for k, r in enumerate(paid):
            require(r["case"] == case and r["arm"] == ARMS[k], "mismatched purchase")
            require(
                int(r["count"]) == 2
                and int(r["cap"]) == 5000000
                and int(r["after"]) == 0,
                "bad clock",
            )
            rows[r["arm"]] = state(r, g, [])
    return quote(case, cap, method, rows, bootstrap, train)
