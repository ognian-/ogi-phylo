"""Explore which eligibility and ranking interventions transfer across two paid panels."""

from collections import defaultdict

import numpy as np
from alternatives_race_model import CASES
from frontier_actions import require
from reach_panel_runs import pin
from repairs_race_grade import interval, run
from repairs_race_model import SEED, prior
from survive_predict import read_rows


def batches(w):
    for study, cohort in ((prior(w), "earlier"), (w, "held")):
        pin(study / "panel/live/summary.json")
        groups = defaultdict(list)
        for q in read_rows(study / "race/candidates.tsv"):
            groups[q["case"]].append(q)
        require(all(len(rows) == 2 for rows in groups.values()), "unpaired challenger")
        for eligibility in ("ordinary", "paid", "mode"):
            if eligibility == "mode" and cohort == "earlier":
                continue
            for key in ("gap", "strict", "linear", "full", "margin"):
                votes = {}
                for c, pair in groups.items():
                    candidates = {
                        "ordinary": [r for r in pair if int(r["eligible"])],
                        "paid": pair,
                        "mode": [r for r in pair if int(r.get("horizon", 0)) >= 4],
                    }[eligibility]
                    if not candidates:
                        continue
                    votes[c] = max(
                        candidates,
                        key=lambda r, key=key: (
                            float(r[key]) * (-1 if key == "gap" else 1)
                        ),
                    )
                yield {
                    "study": cohort,
                    "menu": eligibility,
                    "method": key,
                    "purchased": len(votes),
                    "jobs": sum(int(r["jobs"]) for r in votes.values()),
                    "paid": sum(int(r["work"]) for r in votes.values()),
                    "extra": sum(int(r["extra"]) for r in votes.values()),
                    "lower": sum(int(r["floor_change"]) for r in votes.values()),
                    **interval(
                        [int(votes[c]["margin"]) if c in votes else 0 for c in CASES]
                    ),
                }


def overview(w):
    rows = read_rows(w / "race/lease.tsv")
    forecast = [int(r["horizon"]) for r in rows]
    actual = [int(r["realized"]) for r in rows]
    events = read_rows(w / "race/changes.tsv")
    return [
        {
            "calls": sum(int(r["calls"]) for r in rows),
            "correct": sum(int(r["mode_correct"]) for r in rows),
            "terminal": sum(int(r["terminal"]) > 0 for r in rows),
            "terminal_projected": sum(int(r["pred_terminal"]) > 0 for r in rows),
            "terminal_hits": sum(
                int(r["pred_terminal"]) > 0 and int(r["terminal"]) > 0 for r in rows
            ),
            "mae": sum(int(r["mae"]) for r in rows) / len(rows),
            "horizon_matches": sum(
                a == b for a, b in zip(actual, forecast, strict=True)
            ),
            "shorter": sum(a < b for a, b in zip(actual, forecast, strict=True)),
            "longer": sum(a > b for a, b in zip(actual, forecast, strict=True)),
            "informative": sum(int(r["gapfinal"]) != 0 for r in events),
            "tied_four": sum(
                int(r["gapfinal"]) != 0 and r["gap4"] == "0" for r in events
            ),
            "reversed": sum(int(r["turn"]) for r in events),
        }
    ]


def uncertainty(w):
    rows = read_rows(w / "race/future.tsv")
    for h in (6, 8):
        pairs = defaultdict(list)
        for r in rows:
            if int(r["horizon"]) == h:
                pairs[r["case"]].append(r)
        require(
            len(pairs) == 59 and all(len(v) == 2 for v in pairs.values()),
            "late coverage",
        )
        samples = np.random.default_rng(SEED).integers(
            0, len(pairs), size=(5000, len(pairs))
        )
        for method, control in (
            ("strict", "hold"),
            ("dynamic", "hold"),
            ("dynamic", "static"),
            ("dynamic", "strict"),
            ("quarter", "dynamic"),
            ("residual", "dynamic"),
            ("residual", "shuffle"),
        ):

            def chosen(group, model):
                return int(max(group, key=lambda q: float(q[model]))["value"])

            delta = np.array(
                [chosen(v, method) - chosen(v, control) for v in pairs.values()]
            )
            low, high = np.percentile(delta[samples].sum(1), [2.5, 97.5])
            yield {
                "horizon": h,
                "method": method,
                "control": control,
                "n": len(pairs),
                "gain": int(delta.sum()),
                "wins": int(sum(delta > 0)),
                "losses": int(sum(delta < 0)),
                "lo": float(low),
                "hi": float(high),
            }


def audit(w):
    return {
        "transfer": batches(w),
        "overview": overview(w),
        "late_intervals": uncertainty(w),
    }


if __name__ == "__main__":
    run(audit)
